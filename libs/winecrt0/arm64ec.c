/*
 * Arm64EC support
 *
 * Copyright 2023 Jacek Caban for CodeWeavers
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * In addition to the permissions in the GNU Lesser General Public License,
 * the authors give you unlimited permission to link the compiled version
 * of this file with other programs, and to distribute those programs
 * without any restriction coming from the use of this file.  (The GNU
 * Lesser General Public License restrictions do apply in other respects;
 * for example, they cover modification of the file, and distribution when
 * not linked into another program.)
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

#ifdef __arm64ec__

#include "windef.h"
#include "winnt.h"
#include "wine/asm.h"

/* WineForge-Internal: arm64ec/memory-exit-thunks.
 * LLVM can introduce memory libcalls after ARM64EC call lowering (LLVM #101355).
 * Generate the same exit thunk as a typed call with three integer arguments and
 * a pointer return, then give LLD a weak mapping through each auxiliary IAT slot.
 * Mappings on the function names would affect archive symbol resolution. */
static void * __attribute__((used)) memory_exit_thunk( void *(*func)(void *, const void *, SIZE_T),
                                                       void *dst, const void *src, SIZE_T size )
{
    return func( dst, src, size );
}

__asm__( ".section .hybmp$x,\"yi\"\n\t"
         ".weak __imp_memcpy\n\t"
         ".symidx __imp_memcpy\n\t"
         ".symidx $iexit_thunk$cdecl$i8$i8i8i8\n\t"
         ".word 4\n\t"
         ".weak __imp_memmove\n\t"
         ".symidx __imp_memmove\n\t"
         ".symidx $iexit_thunk$cdecl$i8$i8i8i8\n\t"
         ".word 4\n\t"
         ".weak __imp_memset\n\t"
         ".symidx __imp_memset\n\t"
         ".symidx $iexit_thunk$cdecl$i8$i8i8i8\n\t"
         ".word 4\n\t"
         ".text" );

__ASM_GLOBAL_FUNC( __icall_helper_arm64ec,
                   "stp fp, lr, [sp, #-0x10]!\n\t"
                   ".seh_save_fplr_x 16\n\t"
                   "mov fp, sp\n\t"
                   ".seh_set_fp\n\t"
                   ".seh_endprologue\n\t"
                   "adrp x16, __os_arm64x_dispatch_icall\n\t"
                   "ldr x16, [x16, #:lo12:__os_arm64x_dispatch_icall]\n\t"
                   "blr x16\n\t"
                   ".seh_startepilogue\n\t"
                   "ldp fp, lr, [sp], #0x10\n\t"
                   ".seh_save_fplr_x 0x10\n\t"
                   ".seh_endepilogue\n\t"
		   "br x11" )

#endif /* __arm64ec__ */
