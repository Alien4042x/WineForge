/*
 * Private WebView2 bitmap and cursor support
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

#ifndef __WINE_WIN32U_WEBVIEW_H
#define __WINE_WIN32U_WEBVIEW_H

#include "win32u_private.h"

/*
 * WineForge-Internal: launcher-compat/epic-launcher-v1.
 * WineForge-Feature: launcher-compat/epic-preview-webview2-v1.
 */

struct tagDC;
struct tagWND;

/* A host opts in by its executable path, browser argument and root window class. */
struct webview_host
{
    const WCHAR *image;
    const WCHAR *argument;
    const WCHAR *root_class;
    void (*painted)( HWND root, HWND view, const RECT *rect );
};

extern const struct webview_host epic_preview_host, epic_migrate_host;
extern const struct webview_host *webview_window_host( HWND hwnd );

#define WEBVIEW_BLIT_MAX_SIZE (64 * 1024 * 1024)

struct webview_transfer
{
    DWORD pid, tid;
    size_t size;
    struct webview_blit *blit;
};

/* Prepare under the DC locks. Send takes ownership after both DCs are released. */
extern void webview_prepare_blit( struct webview_transfer *transfer, struct tagDC *dst_dc, struct tagDC *src_dc,
                                  const struct bitblt_coords *dst, const struct bitblt_coords *src );
extern BOOL webview_send_blit( struct webview_transfer *transfer );
extern BOOL webview_receive_blit( const void *buffer, size_t size );
extern UINT webview_cursor_id( HCURSOR cursor );
extern HCURSOR webview_local_cursor( HWND hwnd, HCURSOR cursor );

extern HRGN epic_preview_shape( const struct tagWND *win );
extern void epic_preview_resize( const struct tagWND *win, const RECT *old, const RECT *client );
extern BOOL epic_preview_reset_maximized_pos( struct tagWND *win );
extern BOOL defer_epic_preview_flush( HWND hwnd );

#endif
