/*
 * WineForge-Internal: launcher-compat/shared-cef-process-arguments-v1.
 * WineForge launcher compatibility policy
 *
 * Copyright (C) 2026 Radim Vesely for Hedera
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 */

#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "winternl.h"

#include "launchers.h"

struct launcher_process_policy
{
    const WCHAR *exe_name;
    const WCHAR *path;
    const WCHAR *path_alt;
    const WCHAR *excluded_path;
    const WCHAR *excluded_path_alt;
    const WCHAR *blocked_args[3];
    const WCHAR *append_args;
};

static const struct launcher_process_policy launcher_process_policies[] =
{
    /* WineForge-Internal: launcher-compat/steam-cef-software-v1.
     * Keep the software compositor in the browser so Steam's login window
     * gets frames while the renderer remains independently restartable.
     * Leave child command lines and game graphics settings untouched. */
    {
        L"steamwebhelper.exe",
        L"\\Steam\\bin\\cef\\",
        L"/Steam/bin/cef/",
        NULL,
        NULL,
        {L"--type=", NULL, NULL},
        NULL,
    },
    /* WineForge-Internal: launcher-compat/rockstar-cef-in-process-gpu-v1. */
    {
        L"SocialClubHelper.exe",
        L"\\Rockstar Games\\Social Club\\",
        L"/Rockstar Games/Social Club/",
        NULL,
        NULL,
        {L"--type=", L"--in-process-gpu", NULL},
        L" --in-process-gpu",
    },
    /* WineForge-Internal: launcher-compat/ea-app-in-process-gpu-v1. */
    {
        L"EADesktop.exe",
        L"\\Program Files\\Electronic Arts\\EA Desktop\\",
        L"/Program Files/Electronic Arts/EA Desktop/",
        L"\\compatibility32\\",
        L"/compatibility32/",
        {L"--type=", L"--in-process-gpu", NULL},
        L" --in-process-gpu",
    },
    /* WineForge-Internal: launcher-compat/battlenet-in-process-gpu-v1. */
    {
        L"Battle.net.exe",
        L"\\Program Files (x86)\\Battle.net\\",
        L"/Program Files (x86)/Battle.net/",
        NULL,
        NULL,
        {L"--type=", L"--in-process-gpu", NULL},
        L" --in-process-gpu",
    },
    /* WineForge-Internal: launcher-compat/ubisoft-connect-in-process-gpu-v1. */
    {
        L"upc.exe",
        L"\\Program Files (x86)\\Ubisoft\\Ubisoft Game Launcher\\",
        L"/Program Files (x86)/Ubisoft/Ubisoft Game Launcher/",
        NULL,
        NULL,
        {L"--type=", L"--in-process-gpu", NULL},
        L" --in-process-gpu",
    },
};

static const WCHAR steam_cef_root_args[] =
    L" --no-sandbox"
    L" --disable-gpu"
    L" --disable-gpu-compositing"
    L" --in-process-gpu"
    L" --disable-stack-profiler";

static BOOL string_contains_ci( const WCHAR *string, const WCHAR *needle )
{
    SIZE_T needle_len;

    if (!string || !needle) return FALSE;
    needle_len = lstrlenW( needle );
    if (!needle_len) return TRUE;
    for (; *string; string++)
        if (!wcsnicmp( string, needle, needle_len )) return TRUE;
    return FALSE;
}

static BOOL process_matches( const WCHAR *app_name, const struct launcher_process_policy *policy )
{
    const WCHAR *name = app_name, *p;

    if (!app_name) return FALSE;
    for (p = app_name; *p; ++p)
        if (*p == '\\' || *p == '/') name = p + 1;

    return !wcsicmp( name, policy->exe_name ) &&
           (string_contains_ci( app_name, policy->path ) ||
            string_contains_ci( app_name, policy->path_alt ));
}

static BOOL command_line_has_arg_ci( const WCHAR *cmd_line, const WCHAR *argument )
{
    SIZE_T arg_len = lstrlenW( argument );
    const WCHAR *p = cmd_line;
    WCHAR token[64];

    if (!p || !arg_len || arg_len >= ARRAY_SIZE(token)) return FALSE;
    while (*p)
    {
        SIZE_T len = 0, slashes;
        BOOL quoted = FALSE;
        WCHAR ch;

        while (*p == ' ' || *p == '\t') p++;
        while (*p && (quoted || (*p != ' ' && *p != '\t')))
        {
            for (slashes = 0; *p == '\\'; p++) slashes++;
            if (*p == '"')
            {
                SIZE_T count = slashes / 2;
                while (count--)
                {
                    if (len < ARRAY_SIZE(token)) token[len] = '\\';
                    len++;
                }
                if (slashes & 1) ch = *p++;
                else if (quoted && p[1] == '"') { ch = '"'; p += 2; }
                else { quoted = !quoted; p++; continue; }
            }
            else
            {
                while (slashes--)
                {
                    if (len < ARRAY_SIZE(token)) token[len] = '\\';
                    len++;
                }
                if (!*p || (!quoted && (*p == ' ' || *p == '\t'))) break;
                ch = *p++;
            }
            if (len < ARRAY_SIZE(token)) token[len] = ch;
            len++;
        }
        if (len >= arg_len && !wcsnicmp( token, argument, arg_len ) &&
            (argument[arg_len - 1] == '=' || len == arg_len || token[arg_len] == '='))
            return TRUE;
    }
    return FALSE;
}

#ifdef _WIN64
/* Return the first exact switch, or the last value for an option ending in '='. */
static const WCHAR *find_switch_ci( const WCHAR *command, const WCHAR *option, const WCHAR **value_end )
{
    SIZE_T length = lstrlenW( option );
    const WCHAR *match = NULL;

    while (command && *command)
    {
        const WCHAR *start, *end;
        unsigned int backslashes = 0;
        BOOL quoted = FALSE;

        while (*command == ' ' || *command == '\t') command++;
        start = command;
        for (; *command; command++)
        {
            if (*command == '\\')
            {
                backslashes++;
                continue;
            }
            if (*command == '"' && !(backslashes & 1)) quoted = !quoted;
            else if (!quoted && (*command == ' ' || *command == '\t')) break;
            backslashes = 0;
        }
        end = command;
        if (end - start >= 2 && *start == '"' && end[-1] == '"') start++, end--;
        if ((SIZE_T)(end - start) < length || wcsnicmp( start, option, length )) continue;
        if (!value_end)
        {
            if ((SIZE_T)(end - start) == length) return start;
            continue;
        }
        match = start + length;
        *value_end = end;
    }
    return match;
}

static BOOL command_line_has_switch_ci( const WCHAR *command, const WCHAR *option )
{
    return !!find_switch_ci( command, option, NULL );
}

/* WineForge-Internal: launcher-compat/epic-launcher-v1.
 * WineForge-Feature: launcher-compat/epic-preview-webview2-v1.
 * The WebView2 software swap chain still requires WARP and DirectComposition.
 * Keep the redirection bitmap for the Preview browser's GDI output. */
static BOOL is_epic_preview_browser( const WCHAR *app_name, const WCHAR *cmd_line )
{
    static const struct { const WCHAR *image, *arg; } hosts[] =
    {
        { L"\\AppData\\Local\\Epic Games\\Launcher\\EpicGamesLauncher.exe",
          L"--webview-exe-name=EpicGamesLauncher.exe" },
        { L"\\AppData\\Local\\Epic Games\\Launcher\\EpicGamesLauncherMigrate.exe",
          L"--webview-exe-name=EpicGamesLauncherMigrate.exe" },
    };
    static const WCHAR browser[] = L"\\msedgewebview2.exe";
    const UNICODE_STRING *image = &NtCurrentTeb()->Peb->ProcessParameters->ImagePathName;
    SIZE_T i, len;

    if (!app_name || !cmd_line) return FALSE;
    len = lstrlenW( app_name );
    if (len < ARRAY_SIZE(browser) - 1 || wcsicmp( app_name + len - (ARRAY_SIZE(browser) - 1), browser ))
        return FALSE;
    len = image->Length / sizeof(WCHAR);
    for (i = 0; i < ARRAY_SIZE(hosts); i++)
    {
        SIZE_T n = lstrlenW( hosts[i].image );
        if (len < n || wcsnicmp( image->Buffer + len - n, hosts[i].image, n )) continue;
        return command_line_has_switch_ci( cmd_line, L"--embedded-browser-webview=1" ) &&
               command_line_has_switch_ci( cmd_line, hosts[i].arg ) &&
               !string_contains_ci( cmd_line, L"--type=" );
    }
    return FALSE;
}

BOOL prepare_epic_preview_command( const WCHAR *app_name, WCHAR **cmd_line )
{
    static const WCHAR feature[] = L"ForceSWDCompWhenDCompFallbackRequired";
    static const WCHAR option[] = L"--disable-features=";
    const WCHAR *command = *cmd_line, *value, *end, *gpu;
    const WCHAR *item;
    WCHAR *result;
    SIZE_T size, pos;
    BOOL present = FALSE;

    if (!is_epic_preview_browser( app_name, command )) return TRUE;
    gpu = command_line_has_switch_ci( command, L"--disable-gpu" ) ? L"" : L" --disable-gpu";
    value = find_switch_ci( command, option, &end );
    if (value)
    {
        if (end - value >= 2 && *value == '"' && end[-1] == '"') value++, end--;
        for (item = value; item < end; )
        {
            const WCHAR *start = item;
            while (item < end && *item != ',') item++;
            if (item - start == ARRAY_SIZE(feature) - 1 && !wcsncmp( start, feature, ARRAY_SIZE(feature) - 1 ))
                present = TRUE;
            if (item < end) item++;
        }
    }
    if (present && !*gpu) return TRUE;
    size = lstrlenW( command ) + ARRAY_SIZE(option) + ARRAY_SIZE(feature) + lstrlenW( gpu ) + 1;
    if (!(result = RtlAllocateHeap( GetProcessHeap(), 0, size * sizeof(WCHAR) ))) return FALSE;
    /* Preserve WebView2's own list. Chromium uses the last occurrence. */
    if (present) lstrcpyW( result, command );
    else if (value)
    {
        pos = value - command;
        memcpy( result, command, pos * sizeof(WCHAR) );
        lstrcpyW( result + pos, feature );
        if (value < end) lstrcatW( result, L"," );
        lstrcatW( result, value );
    }
    else
    {
        lstrcpyW( result, command );
        lstrcatW( result, L" " );
        lstrcatW( result, option );
        lstrcatW( result, feature );
    }
    lstrcatW( result, gpu );
    *cmd_line = result;
    return TRUE;
}
#endif

/* Restrict the V8 workaround to the installed clients. Preserve explicit
 * JS configuration and leave CEF subprocess arguments to each client. */
static BOOL is_jitless_client( const WCHAR *app_name )
{
    static const WCHAR *const paths[] =
    {
        L"\\Program Files (x86)\\Ubisoft\\Ubisoft Game Launcher\\upc.exe",
        L"\\Program Files (x86)\\Battle.net\\Battle.net.exe",
    };
    unsigned int i, j, len;

    if (!app_name || !app_name[0] || app_name[1] != ':') return FALSE;
    app_name += 2;
    len = lstrlenW( app_name );
    for (i = 0; i < ARRAY_SIZE(paths); ++i)
    {
        if (len != lstrlenW( paths[i] )) continue;
        for (j = 0; j < len; ++j)
        {
            if (app_name[j] == '/' && paths[i][j] == '\\') continue;
            if (wcsnicmp( app_name + j, paths[i] + j, 1 )) break;
        }
        if (j == len) return TRUE;
    }
    return FALSE;
}

const WCHAR *get_launcher_process_args( const WCHAR *app_name, const WCHAR *cmd_line )
{
    unsigned int i, j;

    if (is_jitless_client( app_name ) &&
        !command_line_has_arg_ci( cmd_line, L"--type" ) &&
        !command_line_has_arg_ci( cmd_line, L"--js-flags" ))
    {
        if (command_line_has_arg_ci( cmd_line, L"--in-process-gpu" ))
            return L" --js-flags=--jitless";
        return L" --js-flags=--jitless --in-process-gpu";
    }

    for (i = 0; i < ARRAY_SIZE(launcher_process_policies); i++)
    {
        const struct launcher_process_policy *policy = &launcher_process_policies[i];

        if (!process_matches( app_name, policy )) continue;
        if (string_contains_ci( app_name, policy->excluded_path ) ||
            string_contains_ci( app_name, policy->excluded_path_alt ) ||
            string_contains_ci( cmd_line, policy->excluded_path ) ||
            string_contains_ci( cmd_line, policy->excluded_path_alt ))
            return NULL;
        for (j = 0; j < ARRAY_SIZE(policy->blocked_args) && policy->blocked_args[j]; j++)
            if (command_line_has_arg_ci( cmd_line, policy->blocked_args[j] )) return NULL;
        if (policy == &launcher_process_policies[0] &&
            !command_line_has_arg_ci( cmd_line, L"--type=" ))
            return steam_cef_root_args;
        return policy->append_args;
    }
    return NULL;
}
