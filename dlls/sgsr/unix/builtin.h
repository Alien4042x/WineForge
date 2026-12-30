/* Included by ntdll/unix/loader.c. Keep the original module name and fallback. */
#include "sgsr.h"

static NTSTATUS load_sgsr_builtin( const char *name, struct pe_mapping_info *mapping, USHORT machine,
                                   SECTION_IMAGE_INFORMATION *info, void **module, SIZE_T *size,
                                   ULONG_PTR low, ULONG_PTR high, off_t offset )
{
    OBJECT_ATTRIBUTES attr;
    HANDLE section;
    NTSTATUS status;
    char *path;
    void *candidate = NULL;
    SIZE_T length = 0;
    SECTION_IMAGE_INFORMATION image = {0};

    if (!dll_dir) return STATUS_IMAGE_ALREADY_LOADED;
    path = build_path( dll_dir, name );
    InitializeObjectAttributes( &attr, &mapping->nt_name, 0, 0, NULL );
    /* ARM64EC DLLs may be loadable in an AMD64 process. Require our
     * package architecture on the very section we are about to map. */
    if (!(status = open_dll_file( path, &attr, &section )))
    {
        status = NtQuerySection( section, SectionImageInformation, &image, sizeof(image), NULL );
        if (!status && (image.Machine != IMAGE_FILE_MACHINE_AMD64 || !(image.ImageCharacteristics & IMAGE_FILE_DLL)))
            status = STATUS_INVALID_IMAGE_FORMAT;
        if (!status)
            status = virtual_map_builtin_module( section, &candidate, &length, &image,
                                                 low, high, machine, FALSE, offset );
        NtClose( section );
    }
    TRACE( "SGSR %s for %s status %08x\n", debugstr_a(path), debugstr_us(&mapping->nt_name), status );
    free( path );
    /* An optional provider must not break a valid native mapping. A relocated
     * image is still a success. Discard partial outputs on any real failure. */
    if (status < 0 || !candidate) return STATUS_IMAGE_ALREADY_LOADED;
    *module = candidate;
    *size = length;
    *info = image;
    return status;
}
