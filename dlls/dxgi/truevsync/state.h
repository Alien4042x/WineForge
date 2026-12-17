/*
 * Presentation intervals and swapchain state.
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

#pragma once
#include <stdint.h>

/* The D3DMetal path delegates plain interval 1 only. Preserve
 * flags and multi-refresh requests and pass through if the layer is unknown. */
constexpr unsigned metal_interval(unsigned requested,unsigned flags,bool layer)
{
    return layer && requested==1 && !flags ? 0 : requested;
}

/* Call under the registry lock. Never hold it while calling a DXGI provider. */
struct Creation
{
    void *window;
    Creation *next;
    uint64_t before;
    bool conflict;

    void start(Creation *&head,void *w)
    {
        window=w;
        conflict=false;
        for (auto *p=head;p;p=p->next)
            if (p->window==w) p->conflict=conflict=true;
        next=head;
        head=this;
    }
    uint64_t finish(Creation *&head,uint64_t serial)
    {
        auto **p=&head;
        while (*p && *p!=this) p=&(*p)->next;
        if (!*p) return 0;
        *p=next;
        return conflict || before==serial ? 0 : serial;
    }
};

/* Only transitions enter the lock. A late failure cannot undo a more
 * recent success. While a newer call is pending, it owns the layer. */
struct Transitions
{
    uint64_t issued=0,accepted=0;
    unsigned confirmed=0;
    bool pending=false;
    uint64_t start() { pending=true; return ++issued; }
    bool finish(uint64_t id,unsigned mode,bool success)
    {
        if (id==issued) pending=false;
        if (success && id>accepted) { accepted=id; confirmed=mode; }
        return !pending && (id==issued || (success && id==accepted));
    }
};
