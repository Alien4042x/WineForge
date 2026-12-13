/*
 * WebView2 cross-process GDI bitmap and cursor transfer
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

WINE_DEFAULT_DEBUG_CHANNEL(bitblt);
WINE_DECLARE_DEBUG_CHANNEL(cursor);

/* Register only hosts verified to use WebView2 software GDI presentation. */
static const struct webview_host *const hosts[] = { &epic_migrate_host, &epic_preview_host };

/* Only the owner of the top-level window has the macdrv surface.
 * Pass pixels and a window handle so the owner can apply the live clip. */
struct webview_blit
{
    UINT hwnd;
    RECT rect;
    BYTE bits[];
};

static BOOL image_ends_with( const WCHAR *suffix )
{
    const UNICODE_STRING *path = &NtCurrentTeb()->Peb->ProcessParameters->ImagePathName;
    size_t len = path->Length / sizeof(WCHAR), n = lstrlenW( suffix );
    return len >= n && !wcsnicmp( path->Buffer + len - n, suffix, n );
}

static BOOL webview_arg( const WCHAR *arg )
{
    const UNICODE_STRING *cmd = &NtCurrentTeb()->Peb->ProcessParameters->CommandLine;
    size_t i, n = lstrlenW( arg ), len = cmd->Length / sizeof(WCHAR);
    const WCHAR *p = cmd->Buffer;
    for (i = 0; i + n <= len; i++)
        if ((!i || p[i - 1] == ' ' || p[i - 1] == '"') && !wcsnicmp( p + i, arg, n ) &&
            (i + n == len || p[i + n] == ' ' || p[i + n] == '"')) return TRUE;
    return FALSE;
}

static BOOL webview_class( HWND hwnd, const WCHAR *expected )
{
    WCHAR name[64];
    UNICODE_STRING str = {0, sizeof(name), name};
    int len = NtUserGetClassName( hwnd, FALSE, &str );
    return len && len == lstrlenW( expected ) && !memcmp( name, expected, len * sizeof(WCHAR) );
}

static const struct webview_host *current_host(void)
{
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(hosts); i++)
        if (image_ends_with( hosts[i]->image )) return hosts[i];
    return NULL;
}

const struct webview_host *webview_window_host( HWND hwnd )
{
    const struct webview_host *host = current_host();
    return host && webview_class( hwnd, host->root_class ) ? host : NULL;
}

static const struct webview_host *browser_host( BOOL gpu )
{
    unsigned int i;

    if (!image_ends_with( u"\\msedgewebview2.exe" ) ||
        (gpu && !webview_arg( u"--type=gpu-process" )) ||
        !webview_arg( u"--embedded-browser-webview=1" )) return NULL;
    for (i = 0; i < ARRAY_SIZE(hosts); i++)
        if (webview_arg( hosts[i]->argument )) return hosts[i];
    return NULL;
}

static HWND webview_root( HWND hwnd, const struct webview_host *host )
{
    HWND root = NtUserGetAncestor( hwnd, GA_ROOT );
    if (!root || root == hwnd || !webview_class( root, host->root_class )) return 0;
    if (!webview_class( hwnd, u"Chrome_WidgetWin_1" )) return 0;
    return root;
}

static size_t webview_blit_size( const RECT *rect )
{
    size_t size;
    if (rect->left < 0 || rect->top < 0 || rect->right > 8192 || rect->bottom > 8192 ||
        IsRectEmpty( rect )) return 0;
    size = sizeof(struct webview_blit) + (rect->right - rect->left) * (rect->bottom - rect->top) * 4;
    return size <= WEBVIEW_BLIT_MAX_SIZE ? size : 0;
}

BOOL webview_receive_blit( const void *buffer, size_t size )
{
    const struct webview_blit *blit = buffer;
    BITMAPINFO info = {0};
    int width, height, lines;
    HWND hwnd, root;
    HDC dc;
    const struct webview_host *host;

    if (!buffer || size < sizeof(*blit) || size != webview_blit_size( &blit->rect )) return FALSE;
    if (!(host = current_host())) return FALSE;
    hwnd = UlongToHandle( blit->hwnd );
    if (!hwnd || !(root = webview_root( hwnd, host )) || !is_current_thread_window( root )) return FALSE;
    if (!(dc = NtUserGetDC( hwnd ))) return FALSE;
    width = blit->rect.right - blit->rect.left;
    height = blit->rect.bottom - blit->rect.top;
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    lines = NtGdiStretchDIBitsInternal( dc, blit->rect.left, blit->rect.top, width, height,
                                       0, 0, width, height, blit->bits, &info, DIB_RGB_COLORS,
                                       SRCCOPY, sizeof(info), size - sizeof(*blit), NULL );
    NtUserReleaseDC( hwnd, dc );
    if (host->painted && lines == height) host->painted( root, hwnd, &blit->rect );
    TRACE( "webview owner %p child %p rect %s lines %d\n", root, hwnd, wine_dbgstr_rect(&blit->rect), lines );
    return lines == height;
}

void webview_prepare_blit( struct webview_transfer *transfer, DC *dst_dc, DC *src_dc,
                           const struct bitblt_coords *dst, const struct bitblt_coords *src )
{
    const RECT *rect = &dst->visrect;
    const struct webview_host *host;
    struct webview_blit *blit;
    BITMAPOBJ *obj;
    const DIBSECTION *dib;
    HWND hwnd, root;
    int y, bytes;

    if (src_dc->is_display || dst_dc->hClipRgn || dst_dc->hMetaRgn ||
        src->width <= 0 || src->height <= 0 || src->width != dst->width || src->height != dst->height ||
        src->x != dst->x || src->y != dst->y || !EqualRect( &src->visrect, rect )) return;
    if (!(host = browser_host( TRUE )) || !(transfer->size = webview_blit_size( rect ))) return;
    hwnd = NtUserWindowFromDC( dst_dc->hSelf );
    if (!hwnd || !(root = webview_root( hwnd, host )) ||
        !(transfer->tid = get_window_thread( root, &transfer->pid )) || transfer->pid == GetCurrentProcessId()) return;
    if (!(obj = GDI_GetObjPtr( src_dc->hBitmap, NTGDI_OBJ_BITMAP ))) return;
    dib = &obj->dib;
    if (is_bitmapobj_dib( obj ) && dib->dsBm.bmBits && dib->dsBm.bmBitsPixel == 32 &&
        dib->dsBmih.biCompression == BI_RGB && dib->dsBmih.biHeight < 0 &&
        rect->right <= dib->dsBm.bmWidth && rect->bottom <= dib->dsBm.bmHeight &&
        (blit = malloc( transfer->size )))
    {
        transfer->blit = blit;
        blit->hwnd = HandleToUlong( hwnd );
        blit->rect = *rect;
        bytes = (rect->right - rect->left) * 4;
        for (y = rect->top; y < rect->bottom; y++)
            memcpy( blit->bits + (y - rect->top) * bytes, (BYTE *)dib->dsBm.bmBits +
                    (size_t)y * dib->dsBm.bmWidthBytes + rect->left * 4, bytes );
    }
    GDI_ReleaseObj( src_dc->hBitmap );
}

BOOL webview_send_blit( struct webview_transfer *transfer )
{
    DWORD_PTR result = 0;
    BOOL ret;

    /* Both DCs have been released before waiting for the surface owner. */
    ret = send_internal_message_timeout( transfer->pid, transfer->tid, WM_WINE_WEBVIEW_BLIT,
                                         transfer->size, (LPARAM)transfer->blit, SMTO_BLOCK | SMTO_ABORTIFHUNG,
                                         500, &result ) && result;
    TRACE( "webview sent %zu bytes to %04x:%04x result %d\n", transfer->size, transfer->pid, transfer->tid, ret );
    free( transfer->blit );
    return ret;
}

UINT webview_cursor_id( HCURSOR cursor )
{
    return browser_host( FALSE ) ? get_cursor_resource_id( cursor ) : 0;
}

HCURSOR webview_local_cursor( HWND hwnd, HCURSOR cursor )
{
    DWORD_PTR id = 0;
    DWORD pid, tid;

    if (!webview_window_host( hwnd )) return cursor;
    tid = get_cursor_thread( cursor, &pid );
    if (!tid || pid == GetCurrentProcessId()) return cursor;

    /* Unknown custom cursors and unresponsive owners should not leave a
     * resize cursor on top of the browser. Preserve local resize handles. */
    if (!send_internal_message_timeout( pid, tid, WM_WINE_WEBVIEW_CURSOR, HandleToUlong( cursor ),
                                        0, SMTO_BLOCK | SMTO_ABORTIFHUNG, 25, &id )) id = 0;
    switch (id)
    {
    case IDC_ARROW:
    case IDC_IBEAM:
    case IDC_HAND:
    case IDC_CROSS:
    case IDC_WAIT:
    case IDC_APPSTARTING:
    case IDC_NO:
    case IDC_HELP:
        break;
    default:
        id = IDC_ARROW;
    }
    TRACE_(cursor)( "WebView2 foreign cursor %p mapped to %lu\n", cursor, (unsigned long)id );
    return LoadImageW( 0, MAKEINTRESOURCEW( id ), IMAGE_CURSOR, 0, 0, LR_SHARED | LR_DEFAULTSIZE );
}
