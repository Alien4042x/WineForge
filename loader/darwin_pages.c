/*
 * Darwin native page mode
 *
 * Copyright (C) 2026 Radim Vesely for Hedera
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 */

#include "config.h"

#if defined(__APPLE__) && defined(__aarch64__)
#include <crt_externs.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "main.h"
#include "wine/darwin_page_mode.h"

/* darwin-arm64/native-4k-entry-v1. */
void init_darwin_page_mode( char *argv[], const char *(*get_executable_path)(void) )
{
    const char *trace = getenv( "WINE_DARWIN_NATIVE_PAGE_TRACE" );
    int use_4k_pages = darwin_should_use_4k_pages();
    int trace_geometry = trace && !strcmp( trace, "1" );
    long page_size;
    char pid[32];

    if (!use_4k_pages && !trace_geometry) return;

    page_size = sysconf( _SC_PAGESIZE );
    snprintf( pid, sizeof(pid), "%ld", (long)getpid() );
    if (use_4k_pages && page_size != 4096)
    {
        const char *attempt = getenv( "WINE_DARWIN_4K_EXEC_PID" );

        if (page_size <= 0 || (attempt && !strcmp( attempt, pid )))
        {
            fprintf( stderr, "wine: native 4KiB geometry not established pid=%s bytes=%ld\n", pid, page_size );
            exit(1);
        }
        if (__builtin_available(macOS 26.0, *))
        {
            const char *self = get_executable_path();
            posix_spawnattr_t attr;
            int err;

            if (!self || self[0] != '/')
            {
                fprintf( stderr, "wine: native 4KiB executable path unavailable\n" );
                exit(1);
            }
            if (setenv( "WINE_DARWIN_4K_EXEC_PID", pid, 1 ))
            {
                perror( "wine: native 4KiB exec marker" );
                exit(1);
            }
            err = posix_spawnattr_init( &attr );
            if (!err)
            {
                err = posix_spawnattr_setflags( &attr, POSIX_SPAWN_SETEXEC );
                if (!err) err = posix_spawnattr_set_4k_page_size_np( &attr );
                if (!err) err = posix_spawn( NULL, self, NULL, &attr, argv, *_NSGetEnviron() );
                posix_spawnattr_destroy( &attr );
            }
            fprintf( stderr, "wine: native 4KiB exec failed pid=%s error=%d\n", pid, err );
        }
        else fprintf( stderr, "wine: native 4KiB exec requires macOS 26\n" );
        exit(1);
    }
    /* Clear the restart marker after entering 4 KiB mode. */
    if (use_4k_pages && unsetenv( "WINE_DARWIN_4K_EXEC_PID" ))
    {
        perror( "wine: native 4KiB exec marker cleanup" );
        exit(1);
    }
    if (trace_geometry)
        fprintf( stderr, "WFA_NATIVE_GEOMETRY pid=%s bytes=%ld requested4k=%d\n",
                 pid, page_size, use_4k_pages );
}
#endif
