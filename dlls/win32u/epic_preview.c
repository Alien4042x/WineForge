/*
 * Epic Preview and Migrate window layout
 *
 * Copyright (C) 2026 Radim Vesely for WineForge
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

#include "ntstatus.h"
#include "ntgdi_private.h"
#include "ntuser_private.h"
#include "webview.h"

/*
 * WineForge-Internal: launcher-compat/epic-launcher-v1.
 * WineForge-Feature: launcher-compat/epic-preview-webview2-v1.
 */

WINE_DEFAULT_DEBUG_CHANNEL(win);

static void epic_preview_view_painted( HWND root, HWND view, const RECT *rect );

const struct webview_host epic_preview_host =
{
    u"\\AppData\\Local\\Epic Games\\Launcher\\EpicGamesLauncher.exe",
    u"--webview-exe-name=EpicGamesLauncher.exe",
    u"Tauri Window",
    epic_preview_view_painted
};

const struct webview_host epic_migrate_host =
{
    u"\\AppData\\Local\\Epic Games\\Launcher\\EpicGamesLauncherMigrate.exe",
    u"--webview-exe-name=EpicGamesLauncherMigrate.exe",
    u"Window Class",
    NULL
};

/*
 * Keep the previous frame while Wry lays out the main view and the social
 * panel. The USER lock serializes changes. Flushers can hold a GDI lock, so
 * they only read the published handle and timestamp, never a window pointer. */
enum { PREVIEW_LAYOUT = 1, PREVIEW_MAIN = 2, PREVIEW_PANEL = 4 };
static ULONGLONG preview_resize; /* low DWORD is the HWND, high DWORD the first pending resize tick */
static UINT preview_waiting;

static inline HWND preview_resize_window(void)
{
    return UlongToHandle( (DWORD)__atomic_load_n( &preview_resize, __ATOMIC_ACQUIRE ) );
}

BOOL defer_epic_preview_flush( HWND hwnd )
{
    ULONGLONG frame = __atomic_load_n( &preview_resize, __ATOMIC_ACQUIRE );

    if (!frame || UlongToHandle( (DWORD)frame ) != hwnd) return FALSE;
    /* A hidden panel or a partial-only repaint must not stall presentation.
     * Expiring a batch must not cancel a newer one started on the UI thread. */
    if (NtGetTickCount() - (DWORD)(frame >> 32) < 250) return TRUE;
    __atomic_compare_exchange_n( &preview_resize, &frame, 0, FALSE, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE );
    return FALSE;
}

static void preview_resize_ready( HWND hwnd, UINT drawn )
{
    if (preview_resize_window() != hwnd) return;
    preview_waiting &= ~drawn;
    if (!preview_waiting)
    {
        TRACE( "Epic Preview resize complete %p\n", hwnd );
        __atomic_store_n( &preview_resize, 0, __ATOMIC_RELEASE );
    }
}

static void epic_preview_view_painted( HWND root, HWND view, const RECT *rect )
{
    RECT client, area;
    WND *win;
    UINT dpi;

    if (preview_resize_window() != root || rect->left || rect->top) return;
    if (!(win = get_win_ptr( root )) || win == WND_DESKTOP || win == WND_OTHER_PROCESS) return;
    dpi = get_dpi_for_window( root );
    if (get_client_rect_rel( root, COORDS_SCREEN, &client, dpi ) &&
        get_client_rect_rel( view, COORDS_SCREEN, &area, dpi ) &&
        area.right - area.left == rect->right && area.bottom - area.top == rect->bottom &&
        area.left >= client.left && area.top >= client.top && area.right <= client.right && area.bottom <= client.bottom)
        preview_resize_ready( root, EqualRect( &client, &area ) ? PREVIEW_MAIN : PREVIEW_PANEL );
    release_win_ptr( win );
}

static HWND next_preview_view( HWND root, HWND previous )
{
    static WCHAR name[] = u"WRY_WEBVIEW";
    UNICODE_STRING class = { sizeof(name) - sizeof(WCHAR), sizeof(name), name };
    return NtUserFindWindowEx( root, previous, &class, NULL, 0 );
}

/* Wry supplies the rounded outline for the entire client area. Mirror it
 * only on the backing surface, leaving the Win32 resize border interactive. */
HRGN epic_preview_shape( const WND *win )
{
    const RECT *client = &win->rects.client, *visible = &win->rects.visible;
    HWND view = 0, main = 0;
    RECT rect, bounds, clipped, dummy;
    HRGN shape, part, clip;
    const struct webview_host *host;
    BOOL panel = FALSE;
    UINT dpi;

    if ((win->dwStyle & (WS_CHILD | WS_MINIMIZE)) || (win->dwExStyle & WS_EX_LAYOUTRTL) ||
        !intersect_rect( &rect, client, visible ) || !EqualRect( &rect, client )) return 0;
    host = webview_window_host( win->handle );
    if (host != &epic_preview_host && host != &epic_migrate_host) return 0;

    /* Wry cuts a hole in the main view for the separate social panel.
     * Combine visible siblings in parent client coordinates, in either z-order. */
    if (!(shape = NtGdiCreateRectRgn( 0, 0, 0, 0 ))) return 0;
    dpi = get_dpi_for_window( win->handle );
    SetRect( &bounds, 0, 0, client->right - client->left, client->bottom - client->top );
    while ((view = next_preview_view( win->handle, view )))
    {
        if (!NtUserIsWindowVisible( view ) || !get_window_rect_rel( view, COORDS_PARENT, &rect, dpi ) ||
            !intersect_rect( &clipped, &bounds, &rect )) continue;
        if (!EqualRect( &bounds, &rect )) panel = TRUE;
        if (!(clip = NtGdiCreateRectRgn( clipped.left, clipped.top, clipped.right, clipped.bottom ))) goto failed;
        if (get_window_region( view, FALSE, &part, &dummy ))
        {
            NtGdiDeleteObjectApp( clip );
            goto failed;
        }
        if (!part && host == &epic_migrate_host && EqualRect( &bounds, &rect ))
        {
            /* The helper can draw its 8px corners in HTML alone. */
            int diameter = muldiv( 16, dpi, 96 );
            part = NtGdiCreateRoundRectRgn( 0, 0, bounds.right + 1, bounds.bottom + 1, diameter, diameter );
        }
        if (part)
        {
            if (EqualRect( &bounds, &rect )) main = view;
            NtGdiOffsetRgn( part, rect.left, rect.top );
            NtGdiCombineRgn( clip, clip, part, RGN_AND );
            NtGdiDeleteObjectApp( part );
        }
        NtGdiCombineRgn( shape, shape, clip, RGN_OR );
        NtGdiDeleteObjectApp( clip );
    }
    if (!main || NtGdiGetRgnBox( shape, &rect ) <= NULLREGION || !EqualRect( &bounds, &rect )) goto failed;
    if (host == &epic_preview_host)
        preview_resize_ready( win->handle, PREVIEW_LAYOUT | (panel ? 0 : PREVIEW_PANEL) );
    NtGdiOffsetRgn( shape, client->left - visible->left, client->top - visible->top );
    TRACE( "Epic Preview surface %p view %p region %s\n", win->handle, main, wine_dbgstr_rect(&rect) );
    return shape;

failed:
    NtGdiDeleteObjectApp( shape );
    return 0;
}

void epic_preview_resize( const WND *win, const RECT *old, const RECT *client )
{
    HWND hwnd = win->handle;

    if ((win->dwStyle & (WS_VISIBLE | WS_MINIMIZE)) != WS_VISIBLE ||
        (old->right - old->left == client->right - client->left &&
         old->bottom - old->top == client->bottom - client->top) ||
        webview_window_host( hwnd ) != &epic_preview_host || !next_preview_view( hwnd, 0 )) return;

    /* Coalesce consecutive drag events without extending the deadline. */
    preview_waiting = PREVIEW_LAYOUT | PREVIEW_MAIN | PREVIEW_PANEL;
    if (preview_resize_window() != hwnd)
    {
        ULONGLONG frame = ((ULONGLONG)NtGetTickCount() << 32) | HandleToUlong( hwnd );
        __atomic_store_n( &preview_resize, frame, __ATOMIC_RELEASE );
    }
    TRACE( "Epic Preview resize start %p %s\n", hwnd, wine_dbgstr_rect(client) );
}

BOOL epic_preview_reset_maximized_pos( WND *wnd )
{
    /* Tauri can set WS_MAXIMIZE before showing the window, while its
     * current origin still describes the normal restore position. */
    if ((wnd->dwStyle & (WS_MAXIMIZE | WS_MINIMIZE | WS_VISIBLE)) != WS_MAXIMIZE ||
        webview_window_host( wnd->handle ) != &epic_preview_host) return FALSE;
    wnd->max_pos.x = wnd->max_pos.y = -1;
    return TRUE;
}
