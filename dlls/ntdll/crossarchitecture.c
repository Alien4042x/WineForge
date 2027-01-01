/* WineForge-Internal: arm64ec/crossarchitecture-resume.
 * Apple CrossArchitecture adapter for the ARM64EC dispatcher. */
#ifdef __arm64ec__

#include <stdarg.h>
#include <string.h>
#include "ntstatus.h"
#include "windef.h"
#include "winternl.h"
#include "wine/debug.h"
#include "crossarchitecture.h"

WINE_DEFAULT_DEBUG_CHANNEL(seh);

/* Resolve the provider once. Never inspect module headers or query memory
 * in a signal handler. Neither the EXE name nor the graphics backend matters. */
ULONG_PTR crossarch_init( HMODULE module, ULONG_PTR begin_simulation )
{
    const IMAGE_NT_HEADERS *nt = RtlImageNtHeader( module );
    const BYTE *code;
    MEMORY_BASIC_INFORMATION info;

    if (!nt || nt->FileHeader.TimeDateStamp != CROSSARCH_STAMP ||
        nt->OptionalHeader.SizeOfImage != CROSSARCH_IMAGE_SIZE ||
        begin_simulation != (ULONG_PTR)module + CROSSARCH_BEGIN_RVA) return 0;
    code = *(const BYTE **)((const BYTE *)module + CROSSARCH_SLOT_RVA);
    if (!code || NtQueryVirtualMemory( NtCurrentProcess(), code, MemoryBasicInformation,
                                      &info, sizeof(info), NULL ) ||
        info.BaseAddress != code || info.State != MEM_COMMIT || info.RegionSize < CROSSARCH_RESTORE_SIZE ||
        info.Protect != PAGE_EXECUTE_READ ||
        memcmp( code, (const BYTE *)module + CROSSARCH_TEMPLATE_RVA, CROSSARCH_RESTORE_SIZE )) return 0;
    TRACE( "CrossArchitecture XMM restore active at %p\n", code );
    return (ULONG_PTR)code;
}

/* The provider can replace the inline context before Wine sees SIGUSR1.
 * Keep just the values consumed by the restore, independent of the lifetime
 * of the guest stack. Publish the snapshot only once it is complete. */
void crossarch_capture( struct crossarch_frame *saved, const ARM64EC_NT_CONTEXT *ctx,
                        ULONG_PTR trampoline )
{
    __atomic_store_n( &saved->trampoline, 0, __ATOMIC_RELAXED );
    saved->pc = ctx->Pc;
    saved->sp = ctx->Sp;
    saved->rax = ctx->X8;
    saved->mxcsr = ctx->AMD64_MxCsr;
    memcpy( saved->xmm, ctx->V, sizeof(saved->xmm) );
    __atomic_store_n( &saved->trampoline, trampoline, __ATOMIC_RELEASE );
}
#endif
