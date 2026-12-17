/*
 * The DC identifies the window. Its current surface serial rejects stale requests.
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

INT hedera_escape(PHYSDEV dev, INT escape, INT size, const void *input, INT bytes, void *output)
{
    struct { UINT64 serial; UINT32 mode, version; } arg;
    struct macdrv_win_data *win;
    struct hedera_surface *head;
    UINT64 serial = 0;
    HWND hwnd;

    if (escape != 0x48445631)
    {
        dev = GET_NEXT_PHYSDEV(dev, pExtEscape);
        return dev->funcs->pExtEscape(dev, escape, size, input, bytes, output);
    }
    if (size != sizeof(arg) || bytes != sizeof(serial) || !input || !output) return 0;
    memcpy(&arg, input, sizeof(arg));
    if (arg.version != 1 || arg.mode > 3 || (!arg.serial && arg.mode)) return 0;
    if (!(hwnd = NtUserWindowFromDC(dev->hdc)) || !(win = get_win_data(hwnd))) return 0;
    if ((head = win->metal_surfaces) && (!arg.serial || head->serial == arg.serial))
    {
        serial = head->serial;
        if (arg.serial) macdrv_sync_request(head->signal, arg.mode == 3 ? 0 : arg.mode);
    }
    release_win_data(win);
    memcpy(output, &serial, sizeof(serial));
    return serial != 0;
}
