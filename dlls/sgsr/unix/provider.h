/* Included by ntdll/unix/loadorder.c. Explicit Wine overrides have priority. */
#include "sgsr.h"

static BOOL sgsr_enabled(void)
{
    static WCHAR enabled[] = u"Enabled";
    UNICODE_STRING name = RTL_CONSTANT_STRING( enabled );
    union
    {
        KEY_VALUE_PARTIAL_INFORMATION info;
        BYTE bytes[offsetof(KEY_VALUE_PARTIAL_INFORMATION, Data) + sizeof(DWORD)];
    } value;
    DWORD size, data;
    HANDLE key;
    NTSTATUS status;

    if (wineforge_sgsr_mode >= 0) return wineforge_sgsr_mode;
    if (open_hkcu_key( "Software\\Wine\\SGSR", &key )) return FALSE;
    status = NtQueryValueKey( key, &name, KeyValuePartialInformation, &value, sizeof(value), &size );
    NtClose( key );
    if (status || value.info.Type != REG_DWORD || value.info.DataLength != sizeof(data)) return FALSE;
    memcpy( &data, value.bytes + offsetof(KEY_VALUE_PARTIAL_INFORMATION, Data), sizeof(data) );
    return data == 1;
}

const char *sgsr_provider( const struct pe_mapping_info *mapping )
{
    static const WCHAR dx11[] = u"libxess_dx11.dll", dx12[] = u"libxess.dll";
    const WCHAR *file = mapping->nt_name.Buffer;
    size_t end = mapping->nt_name.Length / sizeof(WCHAR), start = end;

    if (!wineforge_sgsr_mode || mapping->image.machine != IMAGE_FILE_MACHINE_AMD64 ||
        mapping->image.is_hybrid || mapping->image.wine_builtin || mapping->image.wine_fakedll ||
        !(mapping->image.image_charact & IMAGE_FILE_DLL)) return NULL;
    while (start && file[start - 1] != '\\' && file[start - 1] != '/') --start;
    if (end - start == ARRAY_SIZE(dx12) - 1 && !wcsnicmp( file + start, dx12, end - start ))
        return sgsr_enabled() ? "sgsr/libxess.dll" : NULL;
    if (end - start == ARRAY_SIZE(dx11) - 1 && !wcsnicmp( file + start, dx11, end - start ))
        return sgsr_enabled() ? "sgsr/libxess_dx11.dll" : NULL;
    return NULL;
}
