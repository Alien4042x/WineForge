/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef __WINE_NTDLL_HEDERA_SIGNATURE_H
#define __WINE_NTDLL_HEDERA_SIGNATURE_H

#include <stdbool.h>

#if defined(__APPLE__) && defined(__aarch64__) && defined(HEDERA_RELEASE_ENGINE)
extern bool verify_hedera_arm_runtime( const char *loader_path, const char *ntdll_dir );
#else
static inline bool verify_hedera_arm_runtime( const char *loader_path, const char *ntdll_dir )
{
    return true;
}
#endif

#endif
