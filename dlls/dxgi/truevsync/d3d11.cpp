/*
 * D3D11 device and swapchain creation.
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

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include "state.h"
extern "C" __declspec(dllimport) void __cdecl HederaBegin(Creation *,HWND);
extern "C" __declspec(dllimport) void __cdecl HederaChain(Creation *,IDXGISwapChain **);
extern "C" __declspec(dllexport) HRESULT WINAPI HederaDeviceChain(IDXGIAdapter *adapter,
    D3D_DRIVER_TYPE type,HMODULE sw,UINT flags,const D3D_FEATURE_LEVEL *levels,UINT count,UINT sdk,
    const DXGI_SWAP_CHAIN_DESC *desc,IDXGISwapChain **chain,ID3D11Device **device,
    D3D_FEATURE_LEVEL *selected,ID3D11DeviceContext **ctx)
{
    Creation c;
    HederaBegin(&c,desc && chain ? desc->OutputWindow : nullptr);
    HRESULT hr=D3D11CreateDeviceAndSwapChain(adapter,type,sw,flags,levels,count,sdk,desc,chain,device,selected,ctx);
    HederaChain(&c,SUCCEEDED(hr) ? chain : nullptr);
    return hr;
}
