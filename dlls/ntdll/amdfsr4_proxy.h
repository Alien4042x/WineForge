/* WineForge-Internal: arm64/process-dxgi-proxy.
 * Opt in to the installed FG package for bare DXGI imports. Explicit
 * compatibility overrides and absolute backend paths keep their old route. */

struct fg_dependencies
{
    BOOL dxgi, d3d12, fsr;
};

/* A separate AMD FG or swapchain import vetoes the adapter, including
 * when the game will only bind that provider after creating its factory. */
static BOOL fg_note_dependency( const WINE_MODREF *wm, DWORD rva, struct fg_dependencies *deps )
{
    const char *name;

    if (!rva || rva >= wm->ldr.SizeOfImage) return FALSE;
    name = get_rva( wm->ldr.DllBase, rva );
    if (!memchr( name, 0, min( wm->ldr.SizeOfImage - rva, 256 ))) return FALSE;
    if (!_stricmp( name, "amd_fidelityfx_framegeneration_dx12.dll" ) ||
        !_stricmp( name, "amd_fidelityfx_framegeneration_swapchain_dx12.dll" )) return FALSE;
    if (!_stricmp( name, "dxgi.dll" )) deps->dxgi = TRUE;
    else if (!_stricmp( name, "d3d12.dll" )) deps->d3d12 = TRUE;
    else if (!_stricmp( name, "amd_fidelityfx_loader_dx12.dll" ) ||
             !_stricmp( name, "amd_fidelityfx_upscaler_dx12.dll" )) deps->fsr = TRUE;
    return TRUE;
}

/* Inspect only PE metadata. Never resolve a delay thunk or load a library
 * while deciding which DXGI to bind. Unknown layouts keep the backend. */
static BOOL fg_delay_dependencies( const WINE_MODREF *wm, struct fg_dependencies *deps )
{
    const IMAGE_DELAYLOAD_DESCRIPTOR *table;
    ULONG size, i;
    ULONG_PTR offset;

    table = RtlImageDirectoryEntryToData( wm->ldr.DllBase, TRUE, IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT, &size );
    if (!table) return TRUE;
    offset = (ULONG_PTR)table - (ULONG_PTR)wm->ldr.DllBase;
    if (offset >= wm->ldr.SizeOfImage || size > wm->ldr.SizeOfImage - offset ||
        size % sizeof(*table) || size / sizeof(*table) > 1024) return FALSE;
    for (i = 0; i < size / sizeof(*table); ++i)
    {
        static const IMAGE_DELAYLOAD_DESCRIPTOR end;

        if (!table[i].DllNameRVA) return !memcmp( table + i, &end, sizeof(end) );
        if (table[i].Attributes.AllAttributes != 1 || !table[i].ImportAddressTableRVA ||
            !table[i].ImportNameTableRVA ||
            table[i].ImportAddressTableRVA >= wm->ldr.SizeOfImage ||
            table[i].ImportNameTableRVA >= wm->ldr.SizeOfImage ||
            !fg_note_dependency( wm, table[i].DllNameRVA, deps )) return FALSE;
    }
    return FALSE;
}

/* Some engines preload graphics plugins before loading the renderer.
 * A plugin's first DXGI import can bind the backend for the whole process.
 * Only accept both Wine FidelityFX providers from that plugin's directory. */
static BOOL fg_preloaded_sibling( const WINE_MODREF *wm, const WCHAR *name )
{
    const WINE_MODREF *other = find_basename_module( name );
    UNICODE_STRING a = wm->ldr.FullDllName, b;

    if (!other || !(other->ldr.Flags & LDR_WINE_INTERNAL) ||
        !(other->ldr.Flags & LDR_PROCESS_ATTACHED)) return FALSE;
    b = other->ldr.FullDllName;
    if (a.Length <= wm->ldr.BaseDllName.Length || b.Length <= other->ldr.BaseDllName.Length)
        return FALSE;
    a.Length -= wm->ldr.BaseDllName.Length;
    b.Length -= other->ldr.BaseDllName.Length;
    return RtlEqualUnicodeString( &a, &b, TRUE );
}

static BOOL fg_preloaded_pair( const WINE_MODREF *wm )
{
    return fg_preloaded_sibling( wm, L"amd_fidelityfx_loader_dx12.dll" ) &&
           fg_preloaded_sibling( wm, L"amd_fidelityfx_upscaler_dx12.dll" ) &&
           !find_basename_module( L"amd_fidelityfx_framegeneration_dx12.dll" ) &&
           !find_basename_module( L"amd_fidelityfx_framegeneration_swapchain_dx12.dll" );
}

/* A renderer may live in a DLL and its D3D12 dependency may import DXGI
 * first. Never combine unrelated modules to manufacture a renderer. */
static BOOL fg_check_imports( const struct fg_import_scope *scope )
{
    BOOL renderer = FALSE;

    for (; scope; scope = scope->parent)
    {
        struct fg_dependencies deps = {0};
        const WINE_MODREF *wm = scope->module;
        BOOL early_dxgi;
        int i;

        if (wm->system || (wm->ldr.Flags & LDR_WINE_INTERNAL)) continue;
        for (i = 0; i < scope->count; i++)
            if (!fg_note_dependency( wm, scope->imports[i].Name, &deps )) return FALSE;
        early_dxgi = deps.dxgi && !deps.d3d12;
        if (!fg_delay_dependencies( wm, &deps )) return FALSE;
        if (deps.dxgi && deps.d3d12 && (deps.fsr || (early_dxgi && fg_preloaded_pair( wm ))))
            renderer = TRUE;
    }
    return renderer;
}

static BOOL fg_renderer_imports( const struct fg_import_scope *scope )
{
    BOOL renderer;

    __TRY
    {
        renderer = fg_check_imports( scope );
    }
    __EXCEPT_PAGE_FAULT
    {
        return FALSE;
    }
    __ENDTRY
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
