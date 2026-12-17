/*
 * DXGI delegates for IDXGIFactory7.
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

// Generated from DXGI interface signatures by gen-methods.py.
    HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID guid, UINT data_size, const void *data) override
    { auto dx = query<IDXGIObject>(); if (!dx) return E_NOINTERFACE; return dx->SetPrivateData(guid, data_size, data); }
    HRESULT STDMETHODCALLTYPE SetPrivateDataInterface(REFGUID guid, const IUnknown *object) override
    { auto dx = query<IDXGIObject>(); if (!dx) return E_NOINTERFACE; return dx->SetPrivateDataInterface(guid, object); }
    HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID guid, UINT *data_size, void *data) override
    { auto dx = query<IDXGIObject>(); if (!dx) return E_NOINTERFACE; return dx->GetPrivateData(guid, data_size, data); }
    HRESULT STDMETHODCALLTYPE GetParent(REFIID riid, void **parent) override
    { auto dx = query<IDXGIObject>(); if (!dx) return E_NOINTERFACE; return dx->GetParent(riid, parent); }
    HRESULT STDMETHODCALLTYPE EnumAdapters(UINT adapter_idx, IDXGIAdapter **adapter) override
    { auto dx = query<IDXGIFactory>(); if (!dx) return E_NOINTERFACE; return dx->EnumAdapters(adapter_idx, adapter); }
    HRESULT STDMETHODCALLTYPE MakeWindowAssociation(HWND window, UINT flags) override
    { auto dx = query<IDXGIFactory>(); if (!dx) return E_NOINTERFACE; return dx->MakeWindowAssociation(window, flags); }
    HRESULT STDMETHODCALLTYPE GetWindowAssociation(HWND *window) override
    { auto dx = query<IDXGIFactory>(); if (!dx) return E_NOINTERFACE; return dx->GetWindowAssociation(window); }
    HRESULT STDMETHODCALLTYPE CreateSoftwareAdapter(HMODULE swrast, IDXGIAdapter **adapter) override
    { auto dx = query<IDXGIFactory>(); if (!dx) return E_NOINTERFACE; return dx->CreateSoftwareAdapter(swrast, adapter); }
    HRESULT STDMETHODCALLTYPE EnumAdapters1(UINT Adapter, IDXGIAdapter1 **ppAdapter) override
    { auto dx = query<IDXGIFactory1>(); if (!dx) return E_NOINTERFACE; return dx->EnumAdapters1(Adapter, ppAdapter); }
    WINBOOL STDMETHODCALLTYPE IsCurrent() override
    { auto dx = query<IDXGIFactory1>(); if (!dx) return 0; return dx->IsCurrent(); }
    WINBOOL STDMETHODCALLTYPE IsWindowedStereoEnabled() override
    { auto dx = query<IDXGIFactory2>(); if (!dx) return 0; return dx->IsWindowedStereoEnabled(); }
    HRESULT STDMETHODCALLTYPE CreateSwapChainForCoreWindow(IUnknown *pDevice, IUnknown *pWindow, const DXGI_SWAP_CHAIN_DESC1 *pDesc, IDXGIOutput *pRestrictToOutput, IDXGISwapChain1 **ppSwapChain) override
    { auto dx = query<IDXGIFactory2>(); if (!dx) return E_NOINTERFACE; return dx->CreateSwapChainForCoreWindow(pDevice, pWindow, pDesc, pRestrictToOutput, ppSwapChain); }
    HRESULT STDMETHODCALLTYPE GetSharedResourceAdapterLuid(HANDLE hResource, LUID *pLuid) override
    { auto dx = query<IDXGIFactory2>(); if (!dx) return E_NOINTERFACE; return dx->GetSharedResourceAdapterLuid(hResource, pLuid); }
    HRESULT STDMETHODCALLTYPE RegisterStereoStatusWindow(HWND WindowHandle, UINT wMsg, DWORD *pdwCookie) override
    { auto dx = query<IDXGIFactory2>(); if (!dx) return E_NOINTERFACE; return dx->RegisterStereoStatusWindow(WindowHandle, wMsg, pdwCookie); }
    HRESULT STDMETHODCALLTYPE RegisterStereoStatusEvent(HANDLE hEvent, DWORD *pdwCookie) override
    { auto dx = query<IDXGIFactory2>(); if (!dx) return E_NOINTERFACE; return dx->RegisterStereoStatusEvent(hEvent, pdwCookie); }
    void STDMETHODCALLTYPE UnregisterStereoStatus(DWORD dwCookie) override
    { auto dx = query<IDXGIFactory2>(); if (!dx) return; return dx->UnregisterStereoStatus(dwCookie); }
    HRESULT STDMETHODCALLTYPE RegisterOcclusionStatusWindow(HWND WindowHandle, UINT wMsg, DWORD *pdwCookie) override
    { auto dx = query<IDXGIFactory2>(); if (!dx) return E_NOINTERFACE; return dx->RegisterOcclusionStatusWindow(WindowHandle, wMsg, pdwCookie); }
    HRESULT STDMETHODCALLTYPE RegisterOcclusionStatusEvent(HANDLE hEvent, DWORD *pdwCookie) override
    { auto dx = query<IDXGIFactory2>(); if (!dx) return E_NOINTERFACE; return dx->RegisterOcclusionStatusEvent(hEvent, pdwCookie); }
    void STDMETHODCALLTYPE UnregisterOcclusionStatus(DWORD dwCookie) override
    { auto dx = query<IDXGIFactory2>(); if (!dx) return; return dx->UnregisterOcclusionStatus(dwCookie); }
    HRESULT STDMETHODCALLTYPE CreateSwapChainForComposition(IUnknown *pDevice, const DXGI_SWAP_CHAIN_DESC1 *pDesc, IDXGIOutput *pRestrictToOutput, IDXGISwapChain1 **ppSwapChain) override
    { auto dx = query<IDXGIFactory2>(); if (!dx) return E_NOINTERFACE; return dx->CreateSwapChainForComposition(pDevice, pDesc, pRestrictToOutput, ppSwapChain); }
    UINT STDMETHODCALLTYPE GetCreationFlags() override
    { auto dx = query<IDXGIFactory3>(); if (!dx) return 0; return dx->GetCreationFlags(); }
    HRESULT STDMETHODCALLTYPE EnumAdapterByLuid(LUID luid, REFIID iid, void **adapter) override
    { auto dx = query<IDXGIFactory4>(); if (!dx) return E_NOINTERFACE; return dx->EnumAdapterByLuid(luid, iid, adapter); }
    HRESULT STDMETHODCALLTYPE EnumWarpAdapter(REFIID iid, void **adapter) override
    { auto dx = query<IDXGIFactory4>(); if (!dx) return E_NOINTERFACE; return dx->EnumWarpAdapter(iid, adapter); }
    HRESULT STDMETHODCALLTYPE CheckFeatureSupport(DXGI_FEATURE feature, void *support_data, UINT support_data_size) override
    { auto dx = query<IDXGIFactory5>(); if (!dx) return E_NOINTERFACE; return dx->CheckFeatureSupport(feature, support_data, support_data_size); }
    HRESULT STDMETHODCALLTYPE EnumAdapterByGpuPreference(UINT adapter_idx, DXGI_GPU_PREFERENCE gpu_preference, REFIID iid, void **adapter) override
    { auto dx = query<IDXGIFactory6>(); if (!dx) return E_NOINTERFACE; return dx->EnumAdapterByGpuPreference(adapter_idx, gpu_preference, iid, adapter); }
    HRESULT STDMETHODCALLTYPE RegisterAdaptersChangedEvent(HANDLE event, DWORD *cookie) override
    { auto dx = query<IDXGIFactory7>(); if (!dx) return E_NOINTERFACE; return dx->RegisterAdaptersChangedEvent(event, cookie); }
    HRESULT STDMETHODCALLTYPE UnregisterAdaptersChangedEvent(DWORD cookie) override
    { auto dx = query<IDXGIFactory7>(); if (!dx) return E_NOINTERFACE; return dx->UnregisterAdaptersChangedEvent(cookie); }
