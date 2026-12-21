/*
 * Private ARM64EC import resolution in loader.c.
 * WineForge-Internal: truevsync.
 *
 * Copyright (C) 2026 Radim Vesely for Hedera
 * SPDX-License-Identifier: LGPL-2.1-or-later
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

static BOOL use_system_dxgi_name(void);

/* Keep the provider's own imports native. */
static const char *present_forward( const struct import_context *ctx, const char *name )
{
    struct resolve_graphics_runtime_module_params p = {0};
    const WCHAR *importer, *provider;
    const char *forward;
    WINE_MODREF *wm;
    BOOL match = FALSE;
    const RTL_USER_PROCESS_PARAMETERS *params;
    const WCHAR *image, *app;

    if (!__wine_unixlib_handle || ctx->fwd_depth || (name[0] != 'C' && name[0] != 'D')) return NULL;
    if (!strcmp( name, "CreateDXGIFactory" )) forward = "winemac.drv.HederaFactory";
    else if (!strcmp( name, "CreateDXGIFactory1" )) forward = "winemac.drv.HederaFactory1";
    else if (!strcmp( name, "CreateDXGIFactory2" )) forward = "winemac.drv.HederaFactory2";
    else if (!strcmp( name, "D3D11CreateDeviceAndSwapChain" )) forward = "winemac.drv.HederaDeviceChain";
    else return NULL;
    if (!ctx->importer || !(importer = ctx->importer->ldr.BaseDllName.Buffer)) return NULL;
    if (!wcsnicmp( importer, L"wfdx-", 5 )) return NULL;
    if (!ctx->dynamic && (!wcsicmp( importer, L"dxgi.dll" ) || !wcsicmp( importer, L"d3d11.dll" ) ||
        !wcsicmp( importer, L"d3d12.dll" ) || !wcsicmp( importer, L"d3d12core.dll" ))) return NULL;
    params = NtCurrentTeb()->Peb->ProcessParameters;
    image = params ? params->ImagePathName.Buffer : NULL;
    app = image ? wcsrchr( image, '\\' ) : NULL;
    if (!app || !wcsicmp( app + 1, L"steam.exe" ) || !wcsicmp( app + 1, L"steamwebhelper.exe" )) return NULL;
    provider = name[0] == 'C' ? L"dxgi.dll" : L"d3d11.dll";
    if (!(wm = get_modref( ctx->module )) || wcsicmp( wm->ldr.BaseDllName.Buffer, provider )) return NULL;
    p.machine = IMAGE_FILE_MACHINE_ARM64EC;
    p.truevsync = TRUE;
    if (wm != find_basename_module( provider )) return NULL;
    /* A game can supply its own dxgi.dll. Only adapt the selected Wine provider. */
    p.name = provider;
    if (WINE_UNIX_CALL( unix_resolve_graphics_runtime_module, &p ) != STATUS_BUFFER_TOO_SMALL || p.wfdx)
        return NULL;
    /* Steam can attach after the external provider has already loaded. */
    if (name[0] == 'C' && use_system_dxgi_name())
    {
        /* Steam needs the provider's factory for the system DXGI name.
         * Dynamic lookups have no caller identity. Keep direct game imports
         * on TrueVsync, which delegates to the provider after resolution. */
        if (ctx->dynamic || !wcsicmp( importer, L"gameoverlayrenderer64.dll" )) return NULL;
        if (!wcsicmp( wm->ldr.FullDllName.Buffer, L"C:\\windows\\system32\\dxgi.dll" )) return forward;
    }
    if (p.required_size != wm->ldr.FullDllName.Length + 5 * sizeof(WCHAR)) return NULL;
    p.path_size = p.required_size;
    if (!(p.path = RtlAllocateHeap( GetProcessHeap(), 0, p.path_size ))) return NULL;
    match = !WINE_UNIX_CALL( unix_resolve_graphics_runtime_module, &p ) &&
            !wcscmp( p.path + 4, wm->ldr.FullDllName.Buffer );
    RtlFreeHeap( GetProcessHeap(), 0, p.path );
    return match ? forward : NULL;
}

/* Resolve only after WFDX declined the request. Use the provider directly
 * if the driver cannot supply this entry point. */
static BOOL hedera_present_export( const struct import_context *ctx, const char *name, FARPROC *proc )
{
    const char *forward = present_forward( ctx, name );
    struct import_context target;
    WINE_MODREF *driver;

    if (!forward) return FALSE;
    /* Never search the application directory for the Wine driver. */
    driver = find_basename_module( L"winemac.drv" );
    if (driver && !(driver->ldr.Flags & LDR_WINE_INTERNAL)) return FALSE;
    target = *ctx;
    target.load_path = system_dir;
    if (ctx->dynamic) target.importer = get_modref( NtCurrentTeb()->Peb->ImageBaseAddress );
    if (!target.importer) return FALSE;
    TRACE( "TrueVsync %s -> %s\n", name, forward );
    return !find_forwarded_export( &target, forward, proc );
}
