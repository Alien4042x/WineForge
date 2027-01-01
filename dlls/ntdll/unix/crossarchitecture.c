/* WineForge-Internal: arm64ec/crossarchitecture-resume.
 * Darwin side of the CrossArchitecture suspend handshake. */
#if 0
#pragma makedep unix
#endif

#if defined(__APPLE__) && defined(__aarch64__) && defined(__WINE_DARWIN_CUSTOM_X18)
#include "config.h"
#include <stdarg.h>
#include <string.h>
#include <sys/types.h>
#include "ntstatus.h"
#include "windef.h"
#include "winternl.h"
#include "unix_private.h"
#include "crossarchitecture.h"

enum restore_offset
{
    first_xmm = 4,                 /* after ldmxcsr */
    high_xmm = first_xmm + 8 * 8,
    push_pc = high_xmm + 8 * 9,
    load_rax = push_pc + 6,
    return_pc = load_rax + 4
};
C_ASSERT( return_pc + 1 == CROSSARCH_RESTORE_SIZE );

static BOOL at_instruction( ULONG64 offset )
{
    if (!offset || offset == load_rax || offset == return_pc) return TRUE;
    if (offset >= first_xmm && offset < high_xmm) return !((offset - first_xmm) % 8);
    return offset >= high_xmm && offset <= push_pc && !((offset - high_xmm) % 9);
}

/* Complete an interrupted restore before reporting the guest state to the
 * server. Do not touch the state again after wait_suspend. */
BOOL crossarch_finish_restore( CHPE_V2_CPU_AREA_INFO *area, CONTEXT *ctx )
{
    struct crossarch_frame *saved = crossarch_frame_for( area );
    ULONG64 base, offset;

    if (!saved) return FALSE;
    base = __atomic_load_n( &saved->trampoline, __ATOMIC_ACQUIRE );
    if (!base || (offset = ctx->Pc - base) >= CROSSARCH_RESTORE_SIZE || !at_instruction( offset ) ||
        !saved->pc || saved->pc - base < CROSSARCH_RESTORE_SIZE || !is_emulated_code( saved->pc ) ||
        area->ContextAmd64->Pc != ctx->Pc || area->ContextAmd64->Sp != ctx->Sp ||
        area->ContextAmd64->X8 != ctx->X8) return FALSE;

    if (ctx->Sp != saved->sp - (offset > push_pc ? 8 : 0)) return FALSE;
    if (ctx->X8 != (offset == return_pc ? saved->rax : (ULONG_PTR)area->ContextAmd64)) return FALSE;
    if (!offset)
        area->ContextAmd64->AMD64_MxCsr = area->ContextAmd64->AMD64_MxCsr_copy = saved->mxcsr;
    ctx->X8 = saved->rax;
    ctx->Pc = saved->pc;
    ctx->Sp = saved->sp;
    memcpy( ctx->V, saved->xmm, sizeof(saved->xmm) );
    ++saved->completed;
    return TRUE;
}
#endif
