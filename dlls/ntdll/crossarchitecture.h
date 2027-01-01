/* WineForge-Internal: arm64ec/crossarchitecture-resume.
 * Private ABI between the two halves of ntdll. */
#ifndef __WINE_NTDLL_CROSSARCHITECTURE_H
#define __WINE_NTDLL_CROSSARCHITECTURE_H

#include "crossarchitecture_layout.h"

/* In the first page reserved by Wine, place separate aligned AVX storage
 * after the inline xcontext. The provider owns the original YMM0 slot. */
#define CA_ALIGN64(n) (((n) + 63) & ~(SIZE_T)63)
#define CA_XS_START (offsetof(CHPE_V2_CPU_AREA_INFO, EmulatorDataInline) + \
                     sizeof(ARM64EC_NT_CONTEXT) + sizeof(CONTEXT_EX))
#define CA_FRAME_OFFSET CA_ALIGN64(CA_XS_START + sizeof(XSTATE) + 64)

struct crossarch_frame
{
    XSTATE xstate;
    ULONG64 completed; /* Thread-local diagnostic count, following the AVX area. */
    ULONG64 trampoline;
    ULONG64 pc, sp, rax;
    ULONG mxcsr;
    ARM64_NT_NEON128 xmm[16];
};

C_ASSERT( offsetof(struct crossarch_frame, completed) == sizeof(XSTATE) );
C_ASSERT( CA_FRAME_OFFSET + sizeof(struct crossarch_frame) <= 0x1000 );

static inline struct crossarch_frame *crossarch_frame_for( CHPE_V2_CPU_AREA_INFO *area )
{
    const ULONG64 *doorbell;

    if (!area || (void *)area->ContextAmd64 != &area->EmulatorDataInline) return NULL;
    doorbell = (const ULONG64 *)((char *)area + CA_ALIGN64(CA_XS_START) + offsetof(XSTATE, YmmContext));
    /* Only the reviewed provider uses this alias and its adjacent tag. */
    if ((void *)area->SuspendDoorbell != (void *)doorbell || doorbell[1] != 0x78746a6974646231ull)
        return NULL;
    return (struct crossarch_frame *)((char *)area + CA_FRAME_OFFSET);
}

#ifdef __arm64ec__
extern ULONG_PTR crossarch_init( HMODULE module, ULONG_PTR begin_simulation );
extern void crossarch_capture( struct crossarch_frame *saved, const ARM64EC_NT_CONTEXT *ctx,
                               ULONG_PTR trampoline );
#else
extern BOOL crossarch_finish_restore( CHPE_V2_CPU_AREA_INFO *area, CONTEXT *ctx );
#endif
#endif
