/*
 * Darwin ARM64 ABI dispatch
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

#ifndef __WINE_NTDLL_UNIX_SIGNAL_ARM64_DARWIN_H
#define __WINE_NTDLL_UNIX_SIGNAL_ARM64_DARWIN_H

#if defined(__APPLE__) && defined(__WINE_DARWIN_CUSTOM_X18)
# define __WINE_ARM64_TEB_REGISTER_ASM "x24"
/* darwin-arm64/public-x18-native-dispatch-v1.
 * Windows PE uses public x18. The CPU provider may carry private state in x24.
 * Before calling macOS, leave custom-x18 mode and recover the native TEB
 * from pthread TLS. Native dispatch uses fixed x24. Preserve the caller
 * registers and re-enter custom-x18 mode before restoring Windows x18. */
__attribute__((used, noinline, visibility("hidden")))
TEB *darwin_get_native_teb_for_unix_dispatch(void)
{
    struct thread_data *data;
    if (__builtin_available(macOS 26.4, *))
    {
        if (os_custom_x18_abi_enabled()) os_set_custom_x18_abi_enabled( false );
    }
    data = get_thread_data();
    return data ? data->teb : NULL;
}

__attribute__((used, noinline, visibility("hidden")))
void darwin_enter_windows_abi(void)
{
    if (__builtin_available(macOS 26.4, *))
    {
        if (!os_custom_x18_abi_enabled()) os_set_custom_x18_abi_enabled( true );
    }
}


# define __ASM_SAVE_UNIX_CALLER_X24_X25 "stp x11, x25, [x10, #0xc0]\n\t"
# define __ASM_RELOAD_NATIVE_TEB_FOR_SYSCALL \
    "mov x11, x24\n\t" \
    "sub sp, sp, #0x2d0\n\t" \
    "stp x0, x1, [sp, #0x000]\n\t" \
    "stp x2, x3, [sp, #0x010]\n\t" \
    "stp x4, x5, [sp, #0x020]\n\t" \
    "stp x6, x7, [sp, #0x030]\n\t" \
    "stp x8, x9, [sp, #0x040]\n\t" \
    "stp x10, x11, [sp, #0x050]\n\t" \
    "stp x12, x13, [sp, #0x060]\n\t" \
    "stp x14, x15, [sp, #0x070]\n\t" \
    "stp x16, x17, [sp, #0x080]\n\t" \
    "str x30, [sp, #0x098]\n\t" \
    "mrs x10, nzcv\n\t" \
    "mrs x12, fpcr\n\t" \
    "stp x10, x12, [sp, #0x0a0]\n\t" \
    "mrs x10, fpsr\n\t" \
    "str x10, [sp, #0x0b0]\n\t" \
    "stp q0, q1, [sp, #0x0c0]\n\t" \
    "stp q2, q3, [sp, #0x0e0]\n\t" \
    "stp q4, q5, [sp, #0x100]\n\t" \
    "stp q6, q7, [sp, #0x120]\n\t" \
    "stp q8, q9, [sp, #0x140]\n\t" \
    "stp q10, q11, [sp, #0x160]\n\t" \
    "stp q12, q13, [sp, #0x180]\n\t" \
    "stp q14, q15, [sp, #0x1a0]\n\t" \
    "stp q16, q17, [sp, #0x1c0]\n\t" \
    "stp q18, q19, [sp, #0x1e0]\n\t" \
    "stp q20, q21, [sp, #0x200]\n\t" \
    "stp q22, q23, [sp, #0x220]\n\t" \
    "stp q24, q25, [sp, #0x240]\n\t" \
    "stp q26, q27, [sp, #0x260]\n\t" \
    "stp q28, q29, [sp, #0x280]\n\t" \
    "stp q30, q31, [sp, #0x2a0]\n\t" \
    "bl " __ASM_NAME("darwin_get_native_teb_for_unix_dispatch") "\n\t" \
    "str x0, [sp, #0x2c0]\n\t" \
    "ldp q0, q1, [sp, #0x0c0]\n\t" \
    "ldp q2, q3, [sp, #0x0e0]\n\t" \
    "ldp q4, q5, [sp, #0x100]\n\t" \
    "ldp q6, q7, [sp, #0x120]\n\t" \
    "ldp q8, q9, [sp, #0x140]\n\t" \
    "ldp q10, q11, [sp, #0x160]\n\t" \
    "ldp q12, q13, [sp, #0x180]\n\t" \
    "ldp q14, q15, [sp, #0x1a0]\n\t" \
    "ldp q16, q17, [sp, #0x1c0]\n\t" \
    "ldp q18, q19, [sp, #0x1e0]\n\t" \
    "ldp q20, q21, [sp, #0x200]\n\t" \
    "ldp q22, q23, [sp, #0x220]\n\t" \
    "ldp q24, q25, [sp, #0x240]\n\t" \
    "ldp q26, q27, [sp, #0x260]\n\t" \
    "ldp q28, q29, [sp, #0x280]\n\t" \
    "ldp q30, q31, [sp, #0x2a0]\n\t" \
    "ldp x10, x12, [sp, #0x0a0]\n\t" \
    "msr nzcv, x10\n\t" \
    "msr fpcr, x12\n\t" \
    "ldr x10, [sp, #0x0b0]\n\t" \
    "msr fpsr, x10\n\t" \
    "ldp x0, x1, [sp, #0x000]\n\t" \
    "ldp x2, x3, [sp, #0x010]\n\t" \
    "ldp x4, x5, [sp, #0x020]\n\t" \
    "ldp x6, x7, [sp, #0x030]\n\t" \
    "ldp x8, x9, [sp, #0x040]\n\t" \
    "ldp x10, x11, [sp, #0x050]\n\t" \
    "ldp x12, x13, [sp, #0x060]\n\t" \
    "ldp x14, x15, [sp, #0x070]\n\t" \
    "ldp x16, x17, [sp, #0x080]\n\t" \
    "ldr x30, [sp, #0x098]\n\t" \
    "ldr x24, [sp, #0x2c0]\n\t" \
    "add sp, sp, #0x2d0\n\t" \
    "cbnz x24, 9f\n\t" \
    "brk #0xf1\n" \
    "9:\n\t"
# define __ASM_RELOAD_NATIVE_TEB_FOR_UNIX __ASM_RELOAD_NATIVE_TEB_FOR_SYSCALL
# define __ASM_SAVE_WINDOWS_X18_X19 "stp x24, x19, [x10, #0x90]\n\t"
# define __ASM_SAVE_SYSCALL_CALLER_X24_X25 "stp x11, x25, [x10, #0xc0]\n\t"
# define __ASM_RESTORE_UNIX_TEB_HANDOFF \
    "ldp x18, x19, [sp, #0x90]\n\t" \
    "ldr x24, [sp, #0xc0]\n\t"
#else
# define __WINE_ARM64_TEB_REGISTER_ASM "x18"
# define __ASM_RELOAD_NATIVE_TEB_FOR_UNIX
# define __ASM_SAVE_WINDOWS_X18_X19 "stp x18, x19, [x10, #0x90]\n\t"
# define __ASM_SAVE_UNIX_CALLER_X24_X25 "stp x24, x25, [x10, #0xc0]\n\t"
# define __ASM_RELOAD_NATIVE_TEB_FOR_SYSCALL
# define __ASM_SAVE_SYSCALL_CALLER_X24_X25 "stp x24, x25, [x10, #0xc0]\n\t"
# define __ASM_RESTORE_UNIX_TEB_HANDOFF "ldp x18, x19, [sp, #0x90]\n\t"
#endif

#if defined(__APPLE__) && defined(__WINE_DARWIN_CUSTOM_X18)
# define __ASM_DARWIN_CONTEXT_RETURN_TARGET "3f"
# define __ASM_DARWIN_ENTER_WINDOWS_RETURN \
    "1:\n3:\n\t" \
    "mov x19, x0\n\t" \
    "bl " __ASM_NAME("darwin_enter_windows_abi") "\n\t" \
    "mov x0, x19\n\t" \
    "ldr w16, [sp, #0x10c]\n\t" \
    "tbz x16, #1, 2f\n\t"
#else
# define __ASM_DARWIN_CONTEXT_RETURN_TARGET "2f"
# define __ASM_DARWIN_ENTER_WINDOWS_RETURN "1:\n\t"
#endif

#endif
