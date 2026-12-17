/*
 * Hedera Metal adapter for the native callback ABI.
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

#if 0
#pragma makedep unix
#endif
#include "config.h"
#include "hedera_port.h"
#include <stddef.h>
#include <stdlib.h>
#include <stdatomic.h>
#include <string.h>

/* The public packet ends at byte 120. Keep ownership outside that packet. */
struct lease {
    void *handle, *window, *unused, *view;
    int32_t bounds[3][4];
    uint32_t format, reserved;
    void *drag;
    uint32_t state;
    unsigned char tail[20];
    void *owner;
};

_Static_assert(offsetof(struct lease, view)==24, "client view");
_Static_assert(offsetof(struct lease, drag)==88, "drag handle");
_Static_assert(offsetof(struct lease, state)==96, "status bits");
_Static_assert(offsetof(struct lease, owner)==120, "packet size");
_Static_assert(sizeof(struct hm_table)==192, "64-bit service array");

static _Atomic(const struct hm_port *) host;

static struct lease *begin(void *key)
{
    const struct hm_port *p=atomic_load(&host);
    struct hm_surface info={0};
    struct lease *v;
    if (!key || !(v=calloc(1,sizeof *v))) return NULL;
    v->owner=p->acquire(key, &info);
    if (!v->owner || !info.view)
    {
        if (v->owner) p->drop(v->owner);
        free(v);
        return NULL;
    }
    v->handle=key;
    v->view=info.view;
    v->window=info.parent;
    v->drag=info.drag;
    v->format=info.format;
    v->state=info.state;
    memcpy(v->bounds, info.boxes, sizeof v->bounds);
    return v;
}

static void end(struct lease *v)
{
    if (!v) return;
    atomic_load(&host)->drop(v->owner);
    free(v);
}

/* Wine has already initialized the display by the time the adapter is installed. */
static void ready(int request) { (void)request; }

/* All conversions to the host message format happen here. Negative coordinates
 * use the low 32 bits. No truncated pointer values cross the host boundary. */
#define U(x) ((uintptr_t)(x))
#define SEND(op,...) atomic_load(&host)->call(op,(const uint64_t[9]){__VA_ARGS__})
typedef uint32_t u32;
static int read_value(void *key,const char *name,u32 *unused,u32 *type,void *dst,u32 *bytes)
{ return SEND(HM_READ,U(key),U(name),U(unused),U(type),U(dst),U(bytes)); }
static int write_value(void *key,const char *name,u32 unused,u32 type,const void *src,u32 bytes)
{ return SEND(HM_WRITE,U(key),U(name),unused,type,U(src),bytes); }
static int find(void *root,const char *name,u32 mode,u32 access,void **result)
{ return SEND(HM_FIND,U(root),U(name),mode,access,U(result)); }
static int create(void *root,const char *name,u32 zero,char *kind,u32 mode,u32 access,
                  void *security,void **result,u32 *action)
{ return SEND(HM_CREATE,U(root),U(name),zero,U(kind),mode,access,U(security),U(result),U(action)); }
static int close_key(void *key) { return SEND(HM_CLOSE,U(key)); }
static int screen(void *id,void *data) { return SEND(HM_SCREEN,U(id),U(data)); }
static int bounds(void *rect,u32 style,int menu,u32 more)
{ return SEND(HM_BOUNDS,U(rect),style,U(menu),more); }
static intptr_t attribute(void *key,int i) { return SEND(HM_ATTRIBUTE,U(key),U(i)); }
static int frame(void *key,void *rect) { return SEND(HM_FRAME,U(key),U(rect)); }
static int move(void *key,int x,int y,int w,int h,int paint)
{ return SEND(HM_MOVE,U(key),U(x),U(y),U(w),U(h),U(paint)); }
static int order(void *key,void *after,int x,int y,int w,int h,u32 mode)
{ return SEND(HM_ORDER,U(key),U(after),U(x),U(y),U(w),U(h),mode); }
static int metric(int i) { return SEND(HM_METRIC,U(i)); }
static intptr_t change(void *key,int i,intptr_t value) { return SEND(HM_CHANGE,U(key),U(i),U(value)); }

int hedera_metal_open_v1(const struct hm_port *p, struct hm_table *out, u32 capacity)
{
    const struct hm_port *expected=NULL;
    struct hm_table api;
    unsigned int i;

    if (!p || p->version!=1 || p->bytes!=sizeof(*p) || !out || capacity!=sizeof(*out) ||
        !p->acquire || !p->drop || !p->call) return 0;
    api=(struct hm_table){ .fn={
        [0]=(hm_address)ready, [1]=(hm_address)begin, [2]=(hm_address)end,
        [3]=p->window, [4]=p->device, [5]=p->dispose, [6]=p->view, [7]=p->layer,
        [8]=p->detach, [9]=p->main_thread,
        [10]=(hm_address)read_value, [11]=(hm_address)write_value, [12]=(hm_address)find,
        [13]=(hm_address)create, [14]=(hm_address)close_key, [15]=p->monitors,
        [16]=(hm_address)screen, [17]=(hm_address)bounds, [18]=(hm_address)attribute,
        [19]=(hm_address)frame, [20]=(hm_address)move, [21]=(hm_address)order,
        [22]=(hm_address)metric, [23]=(hm_address)change
    }};
    for (i=0;i<24;i++) if (!api.fn[i]) return 0;
    if (!atomic_compare_exchange_strong(&host,&expected,p) && expected!=p) return 0;
    *out=api;
    return 1;
}
