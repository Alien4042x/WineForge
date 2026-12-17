/*
 * Methods of HederaMetalLayer. Keep the provider setting for release of the override.
 * WineForge-Internal: truevsync.
 *
 * Copyright (C) 2026 Radim Vesely for Hedera
 * SPDX-License-Identifier: LGPL-2.1-or-later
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

    - (void) setDisplaySyncEnabled:(BOOL)enabled
    {
        @synchronized(self)
        {
            unsigned int mode = signal ? __atomic_load_n(&signal->display_request, __ATOMIC_ACQUIRE) : 0;
            backend_sync = enabled;
            [super setDisplaySyncEnabled:mode ? mode == 2 : enabled];
            __atomic_store_n(&applied_request, mode, __ATOMIC_RELEASE);
        }
    }

    - (void) applyDisplayRequest:(HederaSignal *)s
    {
        unsigned int mode = __atomic_load_n(&s->display_request, __ATOMIC_ACQUIRE);
        if (mode == __atomic_load_n(&applied_request, __ATOMIC_ACQUIRE)) return;
        @synchronized(self)
        {
            unsigned int old = __atomic_load_n(&applied_request, __ATOMIC_RELAXED);
            mode = __atomic_load_n(&s->display_request, __ATOMIC_ACQUIRE);
            if (old == mode) return;
            if (!old) backend_sync = [super displaySyncEnabled];
            [super setDisplaySyncEnabled:mode ? mode == 2 : backend_sync];
            __atomic_store_n(&applied_request, mode, __ATOMIC_RELEASE);
        }
    }
