/*
 * Hedera Metal service interface and callback table.
 * WineForge-Internal: hedera-metal-v1.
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

#pragma once
#include <stdint.h>

enum hm_call {
    HM_READ, HM_WRITE, HM_FIND, HM_CREATE, HM_CLOSE, HM_SCREEN,
    HM_BOUNDS, HM_ATTRIBUTE, HM_FRAME, HM_MOVE, HM_ORDER, HM_METRIC, HM_CHANGE
};
#ifndef HM_OPS_ONLY
typedef void (*hm_address)(void);
struct hm_table { hm_address fn[24]; };

struct hm_surface {
    void *view, *parent, *drag;
    int32_t boxes[3][4];
    uint32_t format, state;
};

struct hm_port {
    uint32_t version, bytes;
    void *(*acquire)(void *, struct hm_surface *);
    void (*drop)(void *);
    uint64_t (*call)(uint32_t, const uint64_t *);
    hm_address window, device, dispose, view, layer, detach, main_thread, monitors;
};

extern int hedera_metal_open_v1(const struct hm_port *, struct hm_table *, uint32_t);
#endif
