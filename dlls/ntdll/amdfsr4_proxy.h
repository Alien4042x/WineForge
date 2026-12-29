/* WineForge-Internal: arm64/process-dxgi-proxy.
 * Opt in to the installed FG package for bare DXGI imports. Explicit
 * compatibility overrides and absolute backend paths keep their old route. */

/* Inspect only the active import chain. A renderer may live in a DLL
 * and its D3D12 dependency can request DXGI before the renderer does.
 * A separate FG or swapchain import leaves presentation with the game. */
static BOOL fg_renderer_imports( const struct fg_import_scope *scope )
{
    BOOL renderer = FALSE;

    for (; scope; scope = scope->parent)
    {
        BOOL dxgi = FALSE, d3d12 = FALSE, fsr = FALSE;
        const WINE_MODREF *wm = scope->module;
        int i;

        if (wm->system || (wm->ldr.Flags & LDR_WINE_INTERNAL)) continue;
        for (i = 0; i < scope->count; i++)
        {
            DWORD rva = scope->imports[i].Name;
            const char *name;

            if (!rva || rva >= wm->ldr.SizeOfImage) return FALSE;
            name = get_rva( wm->ldr.DllBase, rva );
            if (!memchr( name, 0, min( wm->ldr.SizeOfImage - rva, 256 ))) continue;
            if (!_stricmp( name, "amd_fidelityfx_framegeneration_dx12.dll" ) ||
                !_stricmp( name, "amd_fidelityfx_framegeneration_swapchain_dx12.dll" )) return FALSE;
            if (!_stricmp( name, "dxgi.dll" )) dxgi = TRUE;
            else if (!_stricmp( name, "d3d12.dll" )) d3d12 = TRUE;
            else if (!_stricmp( name, "amd_fidelityfx_loader_dx12.dll" ) ||
                     !_stricmp( name, "amd_fidelityfx_upscaler_dx12.dll" )) fsr = TRUE;
        }
        if (dxgi && d3d12 && fsr) renderer = TRUE;
    }
    return renderer;
}

static BOOL fg_dxgi_runtime_ready(void)
{
    struct resolve_graphics_runtime_module_params params = { .name = L"dxgi.dll",
                                                               .machine = IMAGE_FILE_MACHINE_ARM64EC };
    static const WCHAR backend[] = L"GRAPHICS_BACKEND";
    static const WCHAR active[] = L"ACTIVE_GRAPHICS_BACKEND";
    WCHAR value[16];
    SIZE_T length;
    NTSTATUS status;

    status = RtlQueryEnvironmentVariable( NULL, backend, ARRAY_SIZE(backend) - 1,
                                          value, ARRAY_SIZE(value), &length );
    if (status == STATUS_VARIABLE_NOT_FOUND || (!status && !length))
        status = RtlQueryEnvironmentVariable( NULL, active, ARRAY_SIZE(active) - 1,
                                              value, ARRAY_SIZE(value), &length );
    /* The packaged proxy matches D3DMetal's DXGI export table. */
    if (status || length != 8 || wcsncmp( value, L"d3dmetal", length )) return FALSE;
    if (WINE_UNIX_CALL( unix_resolve_graphics_runtime_module, &params ) != STATUS_BUFFER_TOO_SMALL ||
        params.wfdx) return FALSE;
    params.name = L"d3d12.dll";
    return WINE_UNIX_CALL( unix_resolve_graphics_runtime_module, &params ) == STATUS_BUFFER_TOO_SMALL &&
           !params.wfdx;
}

static NTSTATUS open_automatic_dxgi_proxy( UNICODE_STRING *nt_name, WINE_MODREF **pwm,
                                          HANDLE *mapping, SECTION_IMAGE_INFORMATION *info,
                                          struct file_id *id )
{
    static const WCHAR enabled[] = L"Enabled_Metal_FG";
    static const WCHAR package[] = L"\\fg-4.0.2\\";
    static const WCHAR * const companions[] =
    {
        L"amdxc64.dll", L"metal-fg.dylib", L"amd_fidelityfx_framegeneration_dx12.dll"
    };
    OBJECT_ATTRIBUTES attr;
    FILE_BASIC_INFORMATION file;
    WCHAR value[2];
    SIZE_T length;
    USHORT directory_length;
    unsigned int i;

    if (is_prefix_bootstrap ||
        RtlQueryEnvironmentVariable( NULL, enabled, ARRAY_SIZE(enabled) - 1,
                                     value, ARRAY_SIZE(value), &length ) ||
        length != 1 || value[0] != '1' || !fg_renderer_imports( fg_imports ) || !fg_dxgi_runtime_ready())
        return STATUS_DLL_NOT_FOUND;

    /* Wine inserts its own runtime ahead of additional WINEDLLPATH entries. */
    if (get_env_var( L"WINEDLLDIR0", ARRAY_SIZE(package) + ARRAY_SIZE(L"amd_fidelityfx_framegeneration_dx12.dll"),
                     nt_name )) return STATUS_DLL_NOT_FOUND;
    if (!nt_name->Length || RtlAppendUnicodeToString( nt_name, package )) goto missing;
    directory_length = nt_name->Length;
    for (i = 0; i < ARRAY_SIZE(companions); i++)
    {
        nt_name->Length = directory_length;
        if (RtlAppendUnicodeToString( nt_name, companions[i] )) goto missing;
        InitializeObjectAttributes( &attr, nt_name, OBJ_CASE_INSENSITIVE, NULL, NULL );
        if (NtQueryAttributesFile( &attr, &file ) || (file.FileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            goto missing;
    }
    nt_name->Length = directory_length;
    if (!RtlAppendUnicodeToString( nt_name, L"dxgi.dll" ) &&
        !open_dll_file( nt_name, pwm, mapping, info, id ))
    {
        TRACE( "automatic DXGI proxy %s\n", debugstr_us(nt_name) );
        return STATUS_SUCCESS;
    }
missing:
    RtlFreeUnicodeString( nt_name );
    nt_name->Buffer = NULL;
    return STATUS_DLL_NOT_FOUND;
}

static NTSTATUS open_process_dxgi_proxy( UNICODE_STRING *nt_name, WINE_MODREF **pwm,
                                        HANDLE *mapping, SECTION_IMAGE_INFORMATION *info,
                                        struct file_id *id )
{
    static const WCHAR proxy_exe[] = L"WINE_DXGI_PROXY_EXE";
    static const WCHAR proxy_dll[] = L"WINE_DXGI_PROXY_DLL";
    const RTL_USER_PROCESS_PARAMETERS *params = NtCurrentTeb()->Peb->ProcessParameters;
    const WCHAR *image = params ? params->ImagePathName.Buffer : NULL;
    const WCHAR *basename = image ? wcsrchr( image, '\\' ) : NULL, *module;
    WCHAR exe[MAX_PATH], dll[1024];
    SIZE_T length;
    NTSTATUS status;

    status = RtlQueryEnvironmentVariable( NULL, proxy_exe, ARRAY_SIZE(proxy_exe) - 1,
                                          exe, ARRAY_SIZE(exe), &length );
    if (status == STATUS_VARIABLE_NOT_FOUND &&
        RtlQueryEnvironmentVariable( NULL, proxy_dll, ARRAY_SIZE(proxy_dll) - 1,
                                     dll, ARRAY_SIZE(dll), &length ) == STATUS_VARIABLE_NOT_FOUND)
        return open_automatic_dxgi_proxy( nt_name, pwm, mapping, info, id );
    if (status || !basename || !*++basename || length != wcslen( basename ) ||
        wcsnicmp( basename, exe, length ))
        return STATUS_DLL_NOT_FOUND;

    status = RtlQueryEnvironmentVariable( NULL, proxy_dll, ARRAY_SIZE(proxy_dll) - 1,
                                          dll, ARRAY_SIZE(dll), &length );
    if (status || length >= ARRAY_SIZE(dll)) return STATUS_DLL_NOT_FOUND;
    dll[length] = 0;
    if (RtlDetermineDosPathNameType_U( dll ) != RtlPathTypeDriveAbsolute ||
        !(module = wcsrchr( dll, '\\' )) || wcsicmp( module + 1, L"dxgi.dll" ))
        return STATUS_DLL_NOT_FOUND;

    if (RtlDosPathNameToNtPathName_U_WithStatus( dll, nt_name, NULL, NULL ))
        return STATUS_DLL_NOT_FOUND;
    if (!(status = open_dll_file( nt_name, pwm, mapping, info, id )))
    {
        TRACE( "process DXGI proxy %s for %s\n", debugstr_us(nt_name), debugstr_w(basename) );
        return STATUS_SUCCESS;
    }
    RtlFreeUnicodeString( nt_name );
    nt_name->Buffer = NULL;
    return STATUS_DLL_NOT_FOUND;
}
