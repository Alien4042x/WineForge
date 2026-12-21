/*
 * WineForge-Internal: arm64/d3dmetal-runtime.
 * Optional WineForge graphics runtime selection on native ARM64 macOS.
 *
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

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ntstatus.h"
#include "windef.h"
#include "winnt.h"
#include "unix_private.h"

#if defined(__APPLE__) && defined(__aarch64__)

/* Keep the PE adapters and their Unix counterpart in one package. The first
 * four modules are shared names, with separate binaries for each backend. */
static const char *const metal_modules[] =
{
    "dxgi.dll", "d3d10core.dll", "d3d11.dll", "winemetal.dll",
    "d3d12.dll", "d3d12core.dll", "nvapi64.dll", "nvngx.dll"
};
enum { common_count = 4 };

static const char *const d3dmetal_modules[] =
{
    "dxgi.dll", "d3d10.dll", "d3d11.dll", "d3d12.dll", "d3d12core.dll",
    "nvapi64.dll", "nvngx-on-metalfx.dll", "nvapi.dll", "nvngx.dll"
};

static pthread_once_t graphics_runtime_once = PTHREAD_ONCE_INIT;
static const char *const *modules = metal_modules;
static unsigned int module_count;
static char *graphics_root;
static BOOL d3dmetal_selected;
static BOOL dxmt_selected;
static BOOL i386_ready;
/* WineForge-Internal: arm64/wfdxcompat. Private PE companions have no Unix library. */
static char *wfdx_root;
static USHORT launcher_flags;
static BOOL wfdx12;
static const char *const launcher_dll = "wfdx-launchers-v1.dll";
static const char *const video_dll = "wfdx-d3d12.dll";

static BOOL runtime_file_readable( const char *root, const char *dir, const char *file )
{
    char *path;
    struct stat st;
    BOOL readable;

    if (asprintf( &path, "%s/%s/%s", root, dir, file ) == -1) return FALSE;
    readable = !stat( path, &st ) && S_ISREG(st.st_mode) && !access( path, R_OK );
    free( path );
    return readable;
}

/* GPTK is external. Only resolve the graphics modules, never add its Wine
 * tree to the general DLL path (it also contains a CPU provider). */
static const char *d3dmetal_file( const char *module )
{
    if (!strcmp( module, "nvapi.dll" )) return "nvapi64.dll";
    if (!strcmp( module, "nvngx.dll" )) return "nvngx-on-metalfx.dll";
    return module;
}

static BOOL d3dmetal_ready( const char *root )
{
    struct stat shared, st;
    char *path;
    unsigned int i;
    BOOL ok;

    if (!runtime_file_readable( root, "external/D3DMetal.framework", "D3DMetal" )) return FALSE;
    if (asprintf( &path, "%s/external/libd3dshared.dylib", root ) == -1) return FALSE;
    ok = !lstat( path, &shared ) && S_ISREG(shared.st_mode) && !access( path, R_OK );
    free( path );
    if (!ok) return FALSE;

    for (i = 0; i < ARRAY_SIZE(d3dmetal_modules); i++)
    {
        const char *module = d3dmetal_modules[i];

        if (strcmp( d3dmetal_file( module ), module )) continue; /* alias */
        if (asprintf( &path, "%s/wine/aarch64-windows/%s", root, module ) == -1) return FALSE;
        ok = !lstat( path, &st ) && S_ISREG(st.st_mode) && !access( path, R_OK );
        free( path );
        if (!ok) return FALSE;

        /* Each Unix link must name this package's shared library. */
        if (asprintf( &path, "%s/wine/aarch64-unix/%.*s.so", root,
                      (int)strlen(module) - 4, module ) == -1) return FALSE;
        ok = !stat( path, &st ) && st.st_dev == shared.st_dev && st.st_ino == shared.st_ino;
        free( path );
        if (!ok) return FALSE;
    }
    return TRUE;
}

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
 * The executable path in main_wargv[0] comes from the mapped image. Never
 * change the inherited backend, even for an updater that starts a game. */
static BOOL is_dxmt_launcher(void)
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
    const WCHAR *image;
    size_t i, end;

    if (main_image_info.Machine != IMAGE_FILE_MACHINE_I386 || !main_wargv || !(image = main_wargv[0]))
        return FALSE;
    for (i = 0; i < ARRAY_SIZE(paths); ++i)
        if (path_ends_with( image, paths[i] )) return TRUE;

    /* Only the numbered Agent.<build> directory under Blizzard's update root. */
    if (!path_ends_with( image, agent )) return FALSE;
    end = wcslen( image ) - (ARRAY_SIZE(agent) - 1);
    for (i = end; i && image[i - 1] >= '0' && image[i - 1] <= '9'; --i) {}
    return i != end && path_tail_matches( image, i, u"\\programdata\\battle.net\\agent\\agent." );
}

static BOOL metal_runtime_ready( const char *root, unsigned int count )
{
    unsigned int i;

    if (!root || root[0] != '/') return FALSE;
    for (i = 0; i < count; i++)
        if (!runtime_file_readable( root, "aarch64-windows", metal_modules[i] )) return FALSE;
    if (!runtime_file_readable( root, "aarch64-unix", "winemetal.so" )) return FALSE;
    /* Reject a Mullion directory accidentally passed as DXMT. */
    return count != common_count || !runtime_file_readable( root, "aarch64-windows", "d3d12core.dll" );
}

static BOOL has_i386_modules( const char *root )
{
    unsigned int i;

    for (i = 0; i < common_count; i++)
        if (!runtime_file_readable( root, "i386-windows", metal_modules[i] )) return FALSE;
    return TRUE;
}

static BOOL init_launcher_dxmt(void)
{
    char *dir, *root;

    /* Only use the installed Wine runtime's sibling package. Do not mix in
     * files from a build tree, a game directory or an inherited search path. */
    if (build_dir || !dll_paths || !dll_paths[0] || !is_dxmt_launcher()) return FALSE;
    if (asprintf( &dir, "%s/../dxmt", dll_paths[0] ) == -1) return FALSE;
    root = realpath( dir, NULL );
    free( dir );
    if (!metal_runtime_ready( root, common_count ) || !has_i386_modules( root ))
    {
        free( root );
        return FALSE;
    }
    dxmt_selected = TRUE;
    module_count = common_count;
    i386_ready = TRUE;
    graphics_root = root;
    return TRUE;
}

static void init_graphics_runtime(void)
{
    const char *backend = getenv( "GRAPHICS_BACKEND" );
    const char *root;

    if (!backend || !backend[0]) backend = getenv( "ACTIVE_GRAPHICS_BACKEND" );
    if (!backend) return;
    if (!strcmp( backend, "d3dmetal" ))
    {
        if (init_launcher_dxmt()) return;
        d3dmetal_selected = TRUE;
        modules = d3dmetal_modules;
        module_count = ARRAY_SIZE(d3dmetal_modules);
        root = getenv( "D3DMETAL_RUNTIME_DIR" );
        if (root && root[0] == '/' && d3dmetal_ready( root ))
            graphics_root = strdup( root );
        return;
    }
    else if (!strcmp( backend, "mullion" ))
    {
        module_count = ARRAY_SIZE(metal_modules);
        root = getenv( "MULLION_RUNTIME_DIR" );
    }
    else if (!strcmp( backend, "dxmt" ))
    {
        dxmt_selected = TRUE;
        module_count = common_count;
        root = getenv( "DXMT_RUNTIME_DIR" );
    }
    else return;

    if (!metal_runtime_ready( root, module_count )) return;
    i386_ready = has_i386_modules( root );
    graphics_root = strdup( root );
}

/* Once the process image and parsed arguments are known, before the PE loader.
 * Do not derive a helper path from the GPTK mount or an inherited Intel runtime. */
void wineforge_init_wfdx(void)
{
    const char *video = getenv( "WFDXCOMPAT_D3D12" );
    const WCHAR *image;
    BOOL install = FALSE, clean = FALSE, service = FALSE;
    unsigned int i;
    char *dir;

    if (!is_arm64ec() || build_dir || !main_wargv || !dll_paths || !dll_paths[0]) return;
    if (!(image = main_wargv[0])) return;
    if (path_ends_with( image, u"\\rockstar games\\launcher\\launcher.exe" ) ||
        path_ends_with( image, u"\\rockstar games\\social club\\socialclubhelper.exe" ))
        launcher_flags = 7; /* context state, GDI, D3D10 */
    else if (path_ends_with( image, u"\\epic games\\launcher\\portal\\binaries\\win64\\epicgameslauncher.exe" ))
    {
        for (i = 1; main_wargv[i]; ++i)
        {
            if (!ntdll_wcsicmp( main_wargv[i], u"-Commandlet=selfupdateinstall" )) install = TRUE;
            if (!ntdll_wcsicmp( main_wargv[i], u"-Commandlet=selfupdateclean" )) clean = TRUE;
            if (!ntdll_wcsicmp( main_wargv[i], u"-RanAsService" )) service = TRUE;
        }
        if ((install && !clean && service) || (clean && !install)) launcher_flags = 9;
    }
    wfdx12 = video && !strcmp( video, "1" );
    if (!launcher_flags && !wfdx12) return;
    pthread_once( &graphics_runtime_once, init_graphics_runtime );
    if (d3dmetal_selected && graphics_root && asprintf( &dir, "%s/../wfdxcompat", dll_paths[0] ) != -1)
    {
        wfdx_root = realpath( dir, NULL );
        free( dir );
    }
    if (!wfdx_root || !runtime_file_readable( wfdx_root, "aarch64-windows", launcher_dll )) launcher_flags = 0;
    if (!wfdx_root || !runtime_file_readable( wfdx_root, "aarch64-windows", video_dll )) wfdx12 = FALSE;
}

static const char *graphics_module_name( const char *name )
{
    unsigned int i;

    if (launcher_flags && !strcasecmp( name, launcher_dll )) return launcher_dll;
    if (wfdx12 && !strcasecmp( name, video_dll )) return video_dll;
    /* Use Wine d3d10 -> d3d10core -> DXGI for the launcher bridge only. */
    if (launcher_flags == 7 && !strcasecmp( name, "d3d10.dll" )) return NULL;
    for (i = 0; i < module_count; i++)
        if (!strcasecmp( name, modules[i] )) return modules[i];
    return NULL;
}

static const char *graphics_module_name_w( const WCHAR *name )
{
    char ascii[64];
    unsigned int i;

    if (!name) return NULL;
    for (i = 0; i < sizeof(ascii); ++i)
    {
        if (name[i] > 127) return NULL;
        if (!(ascii[i] = name[i])) return graphics_module_name( ascii );
    }
    return NULL;
}

#endif /* __APPLE__ && __aarch64__ */

char *wineforge_graphics_pe_path( const char *name, USHORT machine )
{
#if defined(__APPLE__) && defined(__aarch64__)
    const char *root;
    const char *module;
    const char *directory;
    char *path;

    pthread_once( &graphics_runtime_once, init_graphics_runtime );
    root = graphics_root;
    if (!root) return NULL;
    if (machine == IMAGE_FILE_MACHINE_I386)
    {
        if (!i386_ready) return NULL;
        directory = "i386-windows";
    }
    else if (machine == IMAGE_FILE_MACHINE_AMD64 ||
             machine == IMAGE_FILE_MACHINE_ARM64 ||
             machine == IMAGE_FILE_MACHINE_ARM64EC) directory = "aarch64-windows";
    else return NULL;
    if (!(module = graphics_module_name( name )) || wineforge_graphics_module_unavailable( module, machine )) return NULL;
    if (module == launcher_dll || module == video_dll)
        root = wfdx_root;
    else if (d3dmetal_selected)
    {
        directory = "wine/aarch64-windows";
        module = d3dmetal_file( module );
    }
    if (asprintf( &path, "%s/%s/%s", root, directory, module ) == -1) return NULL;
    return path;
#else
    return NULL;
#endif
}

BOOL wineforge_graphics_module_unavailable( const char *name, USHORT machine )
{
#if defined(__APPLE__) && defined(__aarch64__)
    pthread_once( &graphics_runtime_once, init_graphics_runtime );
    if (!graphics_module_name( name )) return FALSE;
    if (!graphics_root) return TRUE;
    if (machine == IMAGE_FILE_MACHINE_I386)
    {
        unsigned int i;

        if (!i386_ready) return TRUE;
        for (i = 0; i < common_count; ++i)
            if (!strcasecmp( name, metal_modules[i] )) return FALSE;
        return TRUE;
    }
    return machine != IMAGE_FILE_MACHINE_AMD64 && machine != IMAGE_FILE_MACHINE_ARM64 &&
           machine != IMAGE_FILE_MACHINE_ARM64EC;
#else
    return FALSE;
#endif
}

char *wineforge_graphics_unixlib_path( const char *name )
{
#if defined(__APPLE__) && defined(__aarch64__)
    const char *root;
    char *path;

    pthread_once( &graphics_runtime_once, init_graphics_runtime );
    root = graphics_root;
    if (!root) return NULL;
    /* Called only after find_builtin_dll selected a PE from this package.
     * All seven verified links point at the same library. */
    if (d3dmetal_selected)
    {
        if (!strncasecmp( name, "wfdx-", 5 )) return NULL;
        if (asprintf( &path, "%s/external/libd3dshared.dylib", root ) == -1) return NULL;
        return path;
    }
    if (strcasecmp( name, "winemetal.so" )) return NULL;
    if (asprintf( &path, "%s/aarch64-unix/winemetal.so", root ) == -1) return NULL;
    return path;
#else
    return NULL;
#endif
}

/* Steam ships a Vulkan loader alongside its CEF binaries. Keep that native
 * module when DXMT is selected, without changing the process's D3D policy. */
BOOL wineforge_dxmt_use_steam_vulkan_loader( const UNICODE_STRING *name )
{
#if defined(__APPLE__) && defined(__aarch64__)
    static const char directory[] = "\\steam\\bin\\cef\\";
    static const char basename[] = "vulkan-1.dll";
    const WCHAR *path = name->Buffer;
    SIZE_T len = name->Length / sizeof(*path), i;
    const SIZE_T dir_len = ARRAY_SIZE(directory) - 1, base_len = ARRAY_SIZE(basename) - 1;

    if (len <= dir_len + base_len) return FALSE;
    if (path[len - base_len - 1] != '\\' && path[len - base_len - 1] != '/') return FALSE;
    for (i = 0; i < base_len; ++i)
    {
        WCHAR ch = path[len - base_len + i];
        if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
        if (ch != basename[i]) return FALSE;
    }

    for (i = 0; i + dir_len <= len - base_len; ++i)
    {
        SIZE_T j;

        for (j = 0; j < dir_len; ++j)
        {
            WCHAR ch = path[i + j];
            if (ch == '/') ch = '\\';
            if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
            if (ch != directory[j]) break;
        }
        if (j == dir_len)
        {
            pthread_once( &graphics_runtime_once, init_graphics_runtime );
            return dxmt_selected && graphics_root;
        }
    }
#endif
    return FALSE;
}

/* The PE loader resolves backend adapters by basename outside the prefix. */
NTSTATUS wineforge_resolve_graphics_runtime_module( void *args )
{
    struct resolve_graphics_runtime_module_params *params = args;
#if defined(__APPLE__) && defined(__aarch64__)
    static const WCHAR unix_prefix[] = {'\\', '?', '?', '\\', 'u', 'n', 'i', 'x'};
    const char *module;
    WCHAR *wide_path;
    char *path;
    size_t path_bytes, path_chars, required_size;

    if (!params || !params->name) return STATUS_INVALID_PARAMETER;
    params->required_size = 0;
    params->wfdx = 0;
    pthread_once( &graphics_runtime_once, init_graphics_runtime );
    /* WineForge-Internal: truevsync. Preserve existing per-app opt-outs
     * as configuration only. No companion is loaded or searched for. */
    if (params->truevsync)
    {
        UNICODE_STRING key;
        if (!d3dmetal_selected || !graphics_root || build_dir || launcher_flags ||
            params->machine != IMAGE_FILE_MACHINE_ARM64EC) return STATUS_DLL_NOT_FOUND;
        init_unicode_string( &key, u"hedera-dxgi.dll" );
        if (get_load_order( &key, TRUE, NULL ) == LO_DISABLED) return STATUS_DLL_NOT_FOUND;
        if (!ntdll_wcsicmp( params->name, u"d3d11.dll" ))
        {
            init_unicode_string( &key, u"hedera-d3d11.dll" );
            if (get_load_order( &key, TRUE, NULL ) == LO_DISABLED) return STATUS_DLL_NOT_FOUND;
        }
    }
    if (!(module = graphics_module_name_w( params->name ))) return STATUS_DLL_NOT_FOUND;
    if (wineforge_graphics_module_unavailable( module, params->machine )) return STATUS_INVALID_IMAGE_FORMAT;
    if (!(path = wineforge_graphics_pe_path( module, params->machine ))) return STATUS_DLL_NOT_FOUND;
    if (params->machine == IMAGE_FILE_MACHINE_ARM64EC)
    {
        if (!strcmp( module, "d3d11.dll" ) || !strcmp( module, "dxgi.dll" )) params->wfdx = launcher_flags;
        if (!strcmp( module, "d3d12.dll" ) && wfdx12) params->wfdx = 12;
    }
    path_bytes = strlen( path );
    if (!(wide_path = malloc( (ARRAY_SIZE(unix_prefix) + path_bytes + 1) * sizeof(WCHAR) )))
    {
        free( path );
        return STATUS_NO_MEMORY;
    }
    memcpy( wide_path, unix_prefix, sizeof(unix_prefix) );
    path_chars = ntdll_umbstowcs( path, path_bytes, wide_path + ARRAY_SIZE(unix_prefix), path_bytes );
    free( path );
    if (path_bytes && !path_chars)
    {
        free( wide_path );
        return STATUS_OBJECT_PATH_INVALID;
    }
    /* WineForge-Internal: arm64/dxmt-canonical-nt-module-name-v1.
     * alloc_module splits BaseDllName on backslashes. Keep the Unix-device
     * path in NT form so basename module lookups find the already loaded DLL. */
    for (size_t i = ARRAY_SIZE(unix_prefix); i < ARRAY_SIZE(unix_prefix) + path_chars; i++)
        if (wide_path[i] == '/') wide_path[i] = '\\';
    wide_path[ARRAY_SIZE(unix_prefix) + path_chars] = 0;
    required_size = (ARRAY_SIZE(unix_prefix) + path_chars + 1) * sizeof(WCHAR);
    if (required_size > 0xffff)
    {
        free( wide_path );
        return STATUS_NAME_TOO_LONG;
    }
    params->required_size = required_size;
    if (!params->path || params->path_size < required_size)
    {
        free( wide_path );
        return STATUS_BUFFER_TOO_SMALL;
    }
    memcpy( params->path, wide_path, required_size );
    free( wide_path );
    return STATUS_SUCCESS;
#else
    if (params) params->required_size = 0;
    return STATUS_DLL_NOT_FOUND;
#endif
}
