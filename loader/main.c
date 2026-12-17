/*
 * Emulator initialisation code
 *
 * Copyright 2000 Alexandre Julliard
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

#include "config.h"

#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dlfcn.h>
#include <limits.h>
#include <stdint.h>
#ifdef HAVE_SYS_SYSCTL_H
# include <sys/sysctl.h>
#endif
#ifdef __APPLE__
# include <crt_externs.h>
# include <dlfcn.h>
# include <mach-o/dyld.h>
# include <mach-o/getsect.h>
# ifdef __aarch64__
#  include <mach/mach.h>
#  include <mach/mach_vm.h>
#  ifdef WINE_ARM64_EARLY_RESERVE
#   include <mach-o/loader.h>
#  endif
# endif
#endif

#include "main.h"

#if defined(__APPLE__) && !defined(HAVE_WINE_PRELOADER)

/* Not using the preloader (ARM64, or x86_64 with Xcode 15.3+):
 * On x86_64, PAGEZERO is one 4K page and then a zero-fill WINE_RESERVE
 * section is used to reserve the low 8GB of address space.
 *
 * On ARM64, PAGEZERO is used to reserve the low 8GB of address space.
 */
#ifdef __x86_64__
__asm__(".zerofill WINE_RESERVE,WINE_RESERVE");
static char __wine_reserve[0x1fffff000] __attribute__((section("WINE_RESERVE, WINE_RESERVE")));
#endif

static struct wine_preload_info preload_info[] =
{
#ifdef __x86_64__
    { __wine_reserve,  sizeof(__wine_reserve)  }, /*         0x1000 -    0x200000000: low 8GB */
#else
    { 0, 0 },                                    /* Filled from the ARM64 host page size and PAGEZERO. */
#endif
    { 0, 0 }                                      /* end of list */
};

__attribute((visibility("default"))) struct wine_preload_info *wine_main_preload_info = preload_info;

#ifdef __aarch64__
static int arm64_reserved_area_owned(const struct wine_preload_info *area, int pagezero)
{
    mach_vm_address_t cursor = (size_t)area->addr;
    mach_vm_address_t end = cursor + area->size;
    unsigned int regions = 0;

    while (cursor < end && regions++ < 4096)
    {
        mach_vm_address_t region = cursor;
        mach_vm_size_t size = 0;
        vm_region_basic_info_data_64_t info = {0};
        mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
        mach_port_t object = MACH_PORT_NULL;
        kern_return_t status = mach_vm_region(mach_task_self(), &region, &size, VM_REGION_BASIC_INFO_64,
                                              (vm_region_info_t)&info, &count, &object);

        if (MACH_PORT_VALID(object)) mach_port_deallocate(mach_task_self(), object);
        if (status != KERN_SUCCESS || region > cursor || size <= cursor - region || size > UINT64_MAX - region ||
            (pagezero && (info.protection || info.max_protection)) ||
            (!pagezero && (info.protection & VM_PROT_EXECUTE))) return 0;
        cursor = region + size;
    }
    return cursor >= end;
}

static void arm64_map_reserved_area(const struct wine_preload_info *area)
{
    if (mmap(area->addr, area->size, PROT_NONE, MAP_FIXED | MAP_NORESERVE | MAP_PRIVATE | MAP_ANON,
             -1, 0) != area->addr)
    {
        perror("wine: failed to map the loader reservation");
        exit(1);
    }
}

#ifdef WINE_ARM64_EARLY_RESERVE
/* darwin-arm64/early-preload-ownership-v1. */
__asm__(".zerofill WFA_NATIVE,reserve");
static char early_native[0x40000000] __attribute__((used,section("WFA_NATIVE,reserve")));
__asm__(".zerofill WINE_TOP_DOWN,reserve");
static char early_high[0x2000000] __attribute__((used,section("WINE_TOP_DOWN,reserve")));
static struct wine_preload_info early_areas[4];

static int early_area(const char *name, unsigned int index, int pagezero)
{
    const struct mach_header_64 *header = (const struct mach_header_64 *)_dyld_get_image_header(0);
    const struct load_command *cmd;
    size_t left, start, end;
    intptr_t slide = _dyld_get_image_vmaddr_slide(0);
    unsigned int i;

    if (!header || header->magic != MH_MAGIC_64 || header->filetype != MH_EXECUTE || slide < 0) return 0;
    cmd = (const struct load_command *)(header + 1);
    left = header->sizeofcmds;
    for (i = 0; i < header->ncmds; ++i)
    {
        if (left < sizeof(*cmd) || cmd->cmdsize < sizeof(*cmd) || cmd->cmdsize > left) return 0;
        if (cmd->cmd == LC_SEGMENT_64 && cmd->cmdsize >= sizeof(struct segment_command_64))
        {
            const struct segment_command_64 *seg = (const struct segment_command_64 *)cmd;
            if (!strncmp(seg->segname, name, sizeof(seg->segname)))
            {
                if (seg->filesize || !seg->vmsize || seg->vmaddr > SIZE_MAX - (size_t)slide) return 0;
                start = pagezero ? 0 : seg->vmaddr + slide;
                if (seg->vmsize > SIZE_MAX - start || start > SIZE_MAX - 0xffff) return 0;
                end = (start + seg->vmsize) & ~(size_t)0xffff;
                start = pagezero ? 0x10000 : (start + 0xffff) & ~(size_t)0xffff;
                if (start >= end || (pagezero && (seg->vmaddr || end < 0x100000000ULL ||
                                                end > (size_t)header))) return 0;
                early_areas[index].addr = (void *)start;
                early_areas[index].size = end - start;
                return 1;
            }
        }
        left -= cmd->cmdsize;
        cmd = (const struct load_command *)((const char *)cmd + cmd->cmdsize);
    }
    return 0;
}

static void init_early_reserved_areas(void)
{
    unsigned int i;
    int low, native, high;

    if (sysconf(_SC_PAGESIZE) != 4096)
    {
        fprintf(stderr, "wine: early ARM64 reservations require native 4 KiB pages (WINE_DARWIN_NATIVE_4K=1)\n");
        exit(1);
    }
    low = early_area("__PAGEZERO", 0, 1);
    native = early_area("WFA_NATIVE", 1, 0);
    high = early_area("WINE_TOP_DOWN", 2, 0);
    if (!low || !native || !high ||
        !arm64_reserved_area_owned(&early_areas[0], 1) ||
        !arm64_reserved_area_owned(&early_areas[1], 0) || !arm64_reserved_area_owned(&early_areas[2], 0))
    {
        fprintf(stderr, "wine: early reservation layout not verified low=%d native=%d high=%d\n", low, native, high);
        exit(1);
    }
    for (i = 0; i < 3; ++i) arm64_map_reserved_area(&early_areas[i]);
    wine_main_preload_info = early_areas;
}
#endif
#endif

static void init_reserved_areas(void)
{
#ifdef __aarch64__
#ifdef WINE_ARM64_EARLY_RESERVE
    init_early_reserved_areas();
#else
    Dl_info dli;
    unsigned long size = 0;
    long page_size = sysconf(_SC_PAGESIZE);

    /* Match the host's geometry before ntdll gives these pages to Wine. */
    if (dladdr(__func__, &dli)) getsegmentdata(dli.dli_fbase, "__PAGEZERO", &size);
    if ((page_size != 4096 && page_size != 16384) || size < 0x200000000ULL ||
        size % page_size || size > (size_t)dli.dli_fbase)
    {
        fprintf(stderr, "wine: invalid ARM64 PAGEZERO geometry\n");
        exit(1);
    }
    preload_info[0].addr = (void *)(uintptr_t)page_size;
    preload_info[0].size = size - page_size;
    if (!arm64_reserved_area_owned(&preload_info[0], 1))
    {
        fprintf(stderr, "wine: ARM64 PAGEZERO reservation has unverified ownership\n");
        exit(1);
    }
    arm64_map_reserved_area(&preload_info[0]);
#endif
#else
    int i;

    for (i = 0; wine_main_preload_info[i].size != 0; i++)
    {
        /* Match how the preloader maps reserved areas: */
        mmap(wine_main_preload_info[i].addr, wine_main_preload_info[i].size, PROT_NONE,
             MAP_FIXED | MAP_NORESERVE | MAP_PRIVATE | MAP_ANON, -1, 0);
    }
#endif
}

#else

/* the preloader will set this variable */
const __attribute((visibility("default"))) struct wine_preload_info *wine_main_preload_info = NULL;

static void init_reserved_areas(void)
{
}

#endif

/* canonicalize path and return its directory name */
static char *realpath_dirname( const char *name )
{
    char *p, *fullpath = realpath( name, NULL );

    if (fullpath)
    {
        p = strrchr( fullpath, '/' );
        if (p == fullpath) p++;
        if (p) *p = 0;
    }
    return fullpath;
}

/* if string ends with tail, remove it */
static char *remove_tail( const char *str, const char *tail )
{
    size_t len = strlen( str );
    size_t tail_len = strlen( tail );
    char *ret;

    if (len < tail_len) return NULL;
    if (strcmp( str + len - tail_len, tail )) return NULL;
    ret = malloc( len - tail_len + 1 );
    memcpy( ret, str, len - tail_len );
    ret[len - tail_len] = 0;
    return ret;
}

/* build a path from the specified dir and name */
static char *build_path( const char *dir, const char *name )
{
    size_t len = strlen( dir );
    char *ret = malloc( len + strlen( name ) + 2 );

    memcpy( ret, dir, len );
    if (len && ret[len - 1] != '/') ret[len++] = '/';
    strcpy( ret + len, name );
    return ret;
}

static const char *get_self_exe(void)
{
#if defined(__linux__) || defined(__FreeBSD_kernel__) || defined(__NetBSD__)
    return "/proc/self/exe";
#elif defined (__FreeBSD__) || defined(__DragonFly__)
    static int pathname[] = { CTL_KERN, KERN_PROC, KERN_PROC_PATHNAME, -1 };
    size_t path_size = PATH_MAX;
    char *path = malloc( path_size );
    if (path && !sysctl( pathname, sizeof(pathname)/sizeof(pathname[0]), path, &path_size, NULL, 0 ))
        return path;
    free( path );
#elif defined(__APPLE__)
    uint32_t path_size = PATH_MAX;
    char *path = malloc( path_size );
    if (path && !_NSGetExecutablePath( path, &path_size ))
        return path;
    free( path );
#endif
    return NULL;
}


static void *try_dlopen( const char *argv0 )
{
    char *dir, *path, *p;
    void *handle;

    if (!argv0) return NULL;
    if (!(dir = realpath_dirname( argv0 ))) return NULL;

    if ((p = remove_tail( dir, "/loader" )))
        path = build_path( p, "dlls/ntdll/ntdll.so" );
#if defined(__APPLE__) && defined(__aarch64__)
    else if ((p = remove_tail( dir, "/wine.app/Contents/MacOS" )))
        path = build_path( p, "ntdll.so" );
#endif
    else
        path = build_path( dir, "ntdll.so" );

    handle = dlopen( path, RTLD_NOW | RTLD_NODELETE );
    free( p );
    free( dir );
    free( path );
    return handle;
}


/**********************************************************************
 *           main
 */
int main( int argc, char *argv[] )
{
    void *handle;

#if defined(__APPLE__) && defined(__aarch64__)
    init_darwin_page_mode( argv, get_self_exe );
#endif

    init_reserved_areas();

    if ((handle = try_dlopen( get_self_exe() )) ||
        (handle = try_dlopen( argv[0] )))
    {
        void (*init_func)(int, char **) = dlsym( handle, "__wine_main" );
        if (init_func) init_func( argc, argv );
        fprintf( stderr, "wine: __wine_main function not found in ntdll.so\n" );
        exit(1);
    }

    fprintf( stderr, "wine: could not load ntdll.so: %s\n", dlerror() );
    pthread_detach( pthread_self() );  /* force importing libpthread for OpenGL */
    exit(1);
}
