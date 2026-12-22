/*
 * Ntdll launcher compatibility
 *
 * Copyright 1996, 1998 Alexandre Julliard
 * Copyright 2003       Eric Pouech
 * Copyright (C) 2026 Radim Vesely for Hedera
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#if 0
#pragma makedep unix
#endif

#include "config.h"

#include <string.h>
#include <strings.h>

#include "ntstatus.h"
#include "windef.h"
#include "winternl.h"
#include "unix_private.h"

/* WineForge-Internal: launcher-compat/process-startup-arguments-v1. */
enum startup_launcher
{
    STARTUP_LAUNCHER_NONE,
    STARTUP_LAUNCHER_BATTLENET,
    STARTUP_LAUNCHER_STEAM,
    STARTUP_LAUNCHER_EPIC,
};

static enum startup_launcher get_startup_launcher( const UNICODE_STRING *image )
{
    static const struct
    {
        const WCHAR *path;
        enum startup_launcher launcher;
    }
    paths[] =
    {
        {u"\\Program Files (x86)\\Battle.net\\Battle.net.exe", STARTUP_LAUNCHER_BATTLENET},
        {u"\\Program Files\\Battle.net\\Battle.net.exe", STARTUP_LAUNCHER_BATTLENET},
        {u"\\Program Files (x86)\\Steam\\steam.exe", STARTUP_LAUNCHER_STEAM},
        {u"\\Program Files\\Steam\\steam.exe", STARTUP_LAUNCHER_STEAM},
        {u"\\Program Files (x86)\\Epic Games\\Launcher\\Portal\\Binaries\\Win32\\EpicGamesLauncher.exe", STARTUP_LAUNCHER_EPIC},
        {u"\\Program Files (x86)\\Epic Games\\Launcher\\Portal\\Binaries\\Win64\\EpicGamesLauncher.exe", STARTUP_LAUNCHER_EPIC},
        {u"\\Program Files\\Epic Games\\Launcher\\Portal\\Binaries\\Win32\\EpicGamesLauncher.exe", STARTUP_LAUNCHER_EPIC},
        {u"\\Program Files\\Epic Games\\Launcher\\Portal\\Binaries\\Win64\\EpicGamesLauncher.exe", STARTUP_LAUNCHER_EPIC},
    };
    static const WCHAR users[] = u"\\Users\\";
    static const WCHAR epic_preview[] = u"\\AppData\\Local\\Epic Games\\Launcher\\EpicGamesLauncher.exe";
    unsigned int i, len = image->Length / sizeof(WCHAR);
    const WCHAR *path;

    if (len <= 6 || wcsncmp( image->Buffer, u"\\??\\", 4 ) || image->Buffer[5] != ':')
        return STARTUP_LAUNCHER_NONE;

    path = image->Buffer + 6;
    len -= 6;
    for (i = 0; i < ARRAY_SIZE(paths); ++i)
        if (len == wcslen( paths[i].path ) && !wcsnicmp( path, paths[i].path, len ))
            return paths[i].launcher;

    /* The per-user Epic Preview is installed directly inside the Windows profile. */
    i = ARRAY_SIZE(users) - 1;
    if (len > i && !wcsnicmp( path, users, i ) && path[i] != '\\')
    {
        while (i < len && path[i] != '\\') ++i;
        if (len - i == ARRAY_SIZE(epic_preview) - 1 && !wcsnicmp( path + i, epic_preview, len - i ))
            return STARTUP_LAUNCHER_EPIC;
    }

    return STARTUP_LAUNCHER_NONE;
}

static BOOL startup_arg_is( const char *arg, const char *option )
{
    unsigned int len = strlen( option );
    return !strncasecmp( arg, option, len ) && (!arg[len] || arg[len] == '=');
}

const WCHAR *wineforge_launcher_startup_args( const UNICODE_STRING *image, const char * const *argv,
                                             unsigned int cmdline_len )
{
    static const WCHAR empty[] = u"";
    enum startup_launcher launcher = get_startup_launcher( image );
    const WCHAR *suffix = empty;
    BOOL has_js = FALSE, has_gpu = FALSE;

    if (!launcher) return empty;
    for (; *argv; ++argv)
    {
        const char *arg = *argv;
        if (!strcmp( arg, "--" ) || startup_arg_is( arg, "--type" ))
            return empty;
        if (launcher == STARTUP_LAUNCHER_STEAM && startup_arg_is( arg, "-tcp" ))
            return empty;
        if (launcher == STARTUP_LAUNCHER_EPIC && startup_arg_is( arg, "-SkipBuildPatchPrereq" ))
            return empty;
        if (launcher == STARTUP_LAUNCHER_BATTLENET)
        {
            if (startup_arg_is( arg, "--js-flags" )) has_js = TRUE;
            if (startup_arg_is( arg, "--in-process-gpu" )) has_gpu = TRUE;
        }
    }

    switch (launcher)
    {
    case STARTUP_LAUNCHER_BATTLENET:
        if (!has_js && !has_gpu) suffix = u" --in-process-gpu --js-flags=--jitless";
        else if (!has_js) suffix = u" --js-flags=--jitless";
        else if (!has_gpu) suffix = u" --in-process-gpu";
        break;
    case STARTUP_LAUNCHER_STEAM:
        suffix = u" -tcp";
        break;
    case STARTUP_LAUNCHER_EPIC:
        suffix = u" -SkipBuildPatchPrereq";
        break;
    default:
        break;
    }

    if (cmdline_len + wcslen( suffix ) * sizeof(WCHAR) >= 32767 * sizeof(WCHAR))
        return empty;
    return suffix;
}

#if defined(__APPLE__) && defined(__aarch64__)

static BOOL path_tail_matches( const WCHAR *path, size_t n, const WCHAR *suffix )
{
    size_t i, m = wcslen( suffix );
    if (m > n) return FALSE;
    path += n - m;
    for (i = 0; i < m; ++i)
    {
        WCHAR c = path[i];
        if (c == '/') c = '\\';
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (c != suffix[i]) return FALSE;
    }
    return TRUE;
}

static BOOL path_ends_with( const WCHAR *path, const WCHAR *suffix )
{
    return path_tail_matches( path, wcslen( path ), suffix );
}

/* WineForge-Internal: launcher-compat/dxmt-process-selection.
 * The executable path comes from the mapped image. Never
 * change the inherited backend, even for an updater that starts a game. */
BOOL wineforge_launcher_prefers_dxmt( USHORT machine, const WCHAR *image )
{
    static const WCHAR *const paths[] =
    {
        u"\\battle.net-setup.exe",
        u"\\battle.net\\battle.net launcher.exe",
        u"\\battle.net\\battle.net.exe",
        u"\\programdata\\battle.net\\agent\\agent.exe",
        u"\\programdata\\battle.net\\agent\\agenthelper.exe",
        u"\\ubisoftconnectinstaller.exe",
        u"\\ubisoft game launcher\\ubisoftconnect.exe",
        u"\\ubisoft game launcher\\upc.exe",
        u"\\ubisoft game launcher\\uplaywebcore.exe",
    };
    static const WCHAR agent[] = u"\\agent.exe";
    size_t i, end;

    if (machine != IMAGE_FILE_MACHINE_I386 || !image) return FALSE;
    for (i = 0; i < ARRAY_SIZE(paths); ++i)
        if (path_ends_with( image, paths[i] )) return TRUE;

    /* Only the numbered Agent.<build> directory under Blizzard's update root. */
    if (!path_ends_with( image, agent )) return FALSE;
    end = wcslen( image ) - (ARRAY_SIZE(agent) - 1);
    for (i = end; i && image[i - 1] >= '0' && image[i - 1] <= '9'; --i) {}
    return i != end && path_tail_matches( image, i, u"\\programdata\\battle.net\\agent\\agent." );
}

/* WineForge-Internal: launcher-compat/wfdx-process-selection. */
USHORT wineforge_launcher_wfdx_flags( const WCHAR *const *argv )
{
    const WCHAR *image = argv[0];
    BOOL install = FALSE, clean = FALSE, service = FALSE;
    unsigned int i;

    if (path_ends_with( image, u"\\rockstar games\\launcher\\launcher.exe" ) ||
        path_ends_with( image, u"\\rockstar games\\social club\\socialclubhelper.exe" ))
        return 7; /* context state, GDI, D3D10 */
    else if (path_ends_with( image, u"\\epic games\\launcher\\portal\\binaries\\win64\\epicgameslauncher.exe" ))
    {
        for (i = 1; argv[i]; ++i)
        {
            if (!ntdll_wcsicmp( argv[i], u"-Commandlet=selfupdateinstall" )) install = TRUE;
            if (!ntdll_wcsicmp( argv[i], u"-Commandlet=selfupdateclean" )) clean = TRUE;
            if (!ntdll_wcsicmp( argv[i], u"-RanAsService" )) service = TRUE;
        }
        if ((install && !clean && service) || (clean && !install)) return 9;
    }
    return 0;
}

/* WineForge-Internal: launcher-compat/battlenet-cef-image-cow. */
BOOL wineforge_launcher_uses_cef_cow( USHORT machine, const WCHAR *const *argv )
{
    unsigned int i;

    if (machine != IMAGE_FILE_MACHINE_I386 ||
        !path_ends_with( argv[0], u"\\program files (x86)\\battle.net\\battle.net.exe" ))
        return FALSE;
    for (i = 1; argv[i]; ++i)
        if (!ntdll_wcsicmp( argv[i], u"--type=renderer" )) return TRUE;
    return FALSE;
}

#endif
