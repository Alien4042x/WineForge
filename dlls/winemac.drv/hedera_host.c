/*
 * Hedera Metal window surfaces and Wine driver services.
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
#include "macdrv.h"
#include "hedera_port.h"

WINE_DEFAULT_DEBUG_CHANNEL(hedera);
DECLSPEC_EXPORT struct hm_table macdrv_functions;
DECLSPEC_EXPORT struct hm_table macdrv_native_functions;

extern void OnMainThread(dispatch_block_t);
static UINT64 pe_callback;

static uint64_t request(uint32_t op, const uint64_t *words)
{
    struct hedera_msg msg = { .dispatch.callback = pe_callback, .op = op };
    void *answer = NULL;
    ULONG size = 0;
    uint64_t result;
    NTSTATUS status;

    memcpy(msg.arg, words, sizeof(msg.arg));
    status = KeUserDispatchCallback(&msg.dispatch, sizeof(msg), &answer, &size);
    if (status || !answer || size != sizeof(result))
    {
        WARN("Hedera PE dispatch %u failed, status %#x, bytes %u\n", op, status, size);
        return op <= HM_CLOSE ? ERROR_GEN_FAILURE : 0;
    }
    memcpy(&result, answer, sizeof(result));
    TRACE("HM_REQUEST %u\n", op);
    return result;
}

/* A caller can return its window packet before requesting a Metal view.
 * Keep the surface with the HWND. Only the Wine thread resolves a queued key.
 * The window lock protects membership, never a win32u release or present. */
struct hedera_surface
{
    struct hedera_surface *next;
    struct client_surface *client;
    HederaSignal *signal;
    uint64_t serial;
};

#include "truevsync_escape.h"

void hedera_destroy_surfaces(struct hedera_surface *head)
{
    while (head)
    {
        struct hedera_surface *next = head->next;
        TRACE("HM_FREE %llu\n", (unsigned long long)head->serial);
        macdrv_release_metal_signal(head->signal);
        client_surface_release(head->client);
        free(head);
        head = next;
    }
}

/* A different thread may have replaced the chain while win32u took
 * its surface lock. Recheck under the window lock that commits visibility.
 * Never take that lock across client_surface_present(). */
bool hedera_accept_restore(const struct macdrv_win_data *win, const struct client_surface *client)
{
    const struct macdrv_thread_data *thread = macdrv_thread_data();
    const macdrv_event *event = thread ? thread->current_event : NULL;
    const struct hedera_surface *item;
    struct hedera_key key;

    if (!event || event->type != METAL_RESTORE) return true;
    key = event->metal_restore;
    if (win->hwnd != key.hwnd) return true;
    for (item = win->metal_surfaces; item; item = item->next)
    {
        if (item->client != client) continue;
        if (item->serial != key.serial || !macdrv_metal_current(item->signal, key.epoch))
        {
            TRACE("HM_STALE %llu\n", (unsigned long long)key.serial);
            return false;
        }
        TRACE("HM_RESTORE %llu\n", (unsigned long long)key.serial);
        break;
    }
    return true;
}

void hedera_restore_surface(struct hedera_key key)
{
    struct macdrv_win_data *win = get_win_data(key.hwnd);
    struct client_surface *client = NULL;
    struct hedera_surface *item;

    if (!win) return;
    for (item = win->metal_surfaces; item; item = item->next)
        if (item->serial == key.serial && macdrv_metal_current(item->signal, key.epoch))
        {
            client = item->client;
            client_surface_add_ref(client);
            break;
        }
    release_win_data(win);
    if (!client) return;
    client_surface_present(client);
    client_surface_release(client);
}

static void *acquire(void *hwnd, struct hm_surface *out)
{
    static uint64_t sequence;
    struct macdrv_win_data *win;
    struct hedera_surface *item, *previous;
    struct client_surface *client;
    WineContentView *view;

    C_ASSERT(sizeof(RECT) == sizeof(out->boxes[0]));

    if (!(item = malloc(sizeof(*item)))) return NULL;
    if (!(client = macdrv_CreateClientSurface(hwnd, 0, FALSE)))
    {
        free(item);
        return NULL;
    }
    view = impl_from_client_surface(client)->cocoa_view;
    item->serial = __atomic_add_fetch(&sequence, 1, __ATOMIC_RELAXED);
    item->client = client;
    item->signal = macdrv_bind_metal_view(view, (struct hedera_key){hwnd, item->serial, 0});
    if (!item->signal)
    {
        client_surface_release(client);
        free(item);
        return NULL;
    }
    use_window_client_surface(client, TRUE);
    if (!(win = get_win_data(hwnd)))
    {
        macdrv_release_metal_signal(item->signal);
        client_surface_release(client);
        free(item);
        return NULL;
    }
    /* A replacement can arrive without a detach callback. Drop only
     * queued work, so another live producer can draw again later. */
    for (previous = win->metal_surfaces; previous; previous = previous->next)
        macdrv_cancel_metal_events(previous->signal);
    item->next = win->metal_surfaces;
    win->metal_surfaces = item;
    TRACE("HM_OWN %llu\n", (unsigned long long)item->serial);
    out->parent = win->cocoa_window;
    out->drag = win->drag_event;
    out->view = view;
    out->format = client->format;
    out->state = win->on_screen | win->shaped << 1 | win->layered << 2 |
                 win->ulw_layered << 3 | win->per_pixel_alpha << 4 | win->minimized << 5;
    memcpy(out->boxes[0], &win->rects.window, sizeof(RECT));
    memcpy(out->boxes[1], &win->rects.visible, sizeof(RECT));
    memcpy(out->boxes[2], &win->rects.client, sizeof(RECT));
    TRACE("HM_ACQUIRE\n");
    return win;
}

static void drop(void *owner)
{
    release_win_data(owner);
    TRACE("HM_DROP\n");
}

static WineWindow *window_for(HWND hwnd, BOOL visible)
{
    return macdrv_get_cocoa_window(hwnd, !!visible);
}

static CAMetalLayer *resolve_layer(WineMetalView *view)
{
    CAMetalLayer *layer = macdrv_view_get_metal_layer(view);
    if (layer) TRACE("HM_LAYER\n");
    return layer;
}

NTSTATUS hedera_attach(UINT64 callback)
{
    static const struct hm_port services = {
        .version = 1, .bytes = sizeof(struct hm_port),
        .acquire = acquire, .drop = drop, .call = request,
        .window = (hm_address)window_for, .device = (hm_address)macdrv_create_metal_device,
        .dispose = (hm_address)macdrv_release_metal_device, .view = (hm_address)macdrv_view_create_metal_view,
        .layer = (hm_address)resolve_layer, .detach = (hm_address)macdrv_view_release_metal_view,
        .main_thread = (hm_address)OnMainThread, .monitors = (hm_address)NtUserEnumDisplayMonitors,
    };

    if (!hedera_metal_open_v1(&services, &macdrv_functions, sizeof(macdrv_functions)))
    {
        ERR("Incompatible Hedera Metal interface\n");
        return STATUS_INVALID_PARAMETER;
    }
    pe_callback = callback;
    macdrv_native_functions = macdrv_functions;
    TRACE("HM_BOUND v1\n");
    return STATUS_SUCCESS;
}
