/*
 * DXGI delegates for IDXGISwapChain4.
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
    HRESULT STDMETHODCALLTYPE GetDevice(REFIID riid, void **device) override
    { auto dx = query<IDXGIDeviceSubObject>(); if (!dx) return E_NOINTERFACE; return dx->GetDevice(riid, device); }
    HRESULT STDMETHODCALLTYPE GetBuffer(UINT buffer_idx, REFIID riid, void **surface) override
    { auto dx = query<IDXGISwapChain>(); if (!dx) return E_NOINTERFACE; return dx->GetBuffer(buffer_idx, riid, surface); }
    HRESULT STDMETHODCALLTYPE SetFullscreenState(BOOL fullscreen, IDXGIOutput *target) override
    { auto dx = query<IDXGISwapChain>(); if (!dx) return E_NOINTERFACE; return dx->SetFullscreenState(fullscreen, target); }
    HRESULT STDMETHODCALLTYPE GetFullscreenState(BOOL *fullscreen, IDXGIOutput **target) override
    { auto dx = query<IDXGISwapChain>(); if (!dx) return E_NOINTERFACE; return dx->GetFullscreenState(fullscreen, target); }
    HRESULT STDMETHODCALLTYPE GetDesc(DXGI_SWAP_CHAIN_DESC *desc) override
    { auto dx = query<IDXGISwapChain>(); if (!dx) return E_NOINTERFACE; return dx->GetDesc(desc); }
    DECLSPEC_CHPE_PATCHABLE HRESULT STDMETHODCALLTYPE ResizeBuffers(UINT buffer_count, UINT width, UINT height, DXGI_FORMAT format, UINT flags) override
    { auto dx = query<IDXGISwapChain>(); if (!dx) return E_NOINTERFACE; return dx->ResizeBuffers(buffer_count, width, height, format, flags); }
    HRESULT STDMETHODCALLTYPE ResizeTarget(const DXGI_MODE_DESC *target_mode_desc) override
    { auto dx = query<IDXGISwapChain>(); if (!dx) return E_NOINTERFACE; return dx->ResizeTarget(target_mode_desc); }
    HRESULT STDMETHODCALLTYPE GetContainingOutput(IDXGIOutput **output) override
    { auto dx = query<IDXGISwapChain>(); if (!dx) return E_NOINTERFACE; return dx->GetContainingOutput(output); }
    HRESULT STDMETHODCALLTYPE GetFrameStatistics(DXGI_FRAME_STATISTICS *stats) override
    { auto dx = query<IDXGISwapChain>(); if (!dx) return E_NOINTERFACE; return dx->GetFrameStatistics(stats); }
    HRESULT STDMETHODCALLTYPE GetLastPresentCount(UINT *last_present_count) override
    { auto dx = query<IDXGISwapChain>(); if (!dx) return E_NOINTERFACE; return dx->GetLastPresentCount(last_present_count); }
    HRESULT STDMETHODCALLTYPE GetDesc1(DXGI_SWAP_CHAIN_DESC1 *pDesc) override
    { auto dx = query<IDXGISwapChain1>(); if (!dx) return E_NOINTERFACE; return dx->GetDesc1(pDesc); }
    HRESULT STDMETHODCALLTYPE GetFullscreenDesc(DXGI_SWAP_CHAIN_FULLSCREEN_DESC *pDesc) override
    { auto dx = query<IDXGISwapChain1>(); if (!dx) return E_NOINTERFACE; return dx->GetFullscreenDesc(pDesc); }
    HRESULT STDMETHODCALLTYPE GetHwnd(HWND *pHwnd) override
    { auto dx = query<IDXGISwapChain1>(); if (!dx) return E_NOINTERFACE; return dx->GetHwnd(pHwnd); }
    HRESULT STDMETHODCALLTYPE GetCoreWindow(REFIID refiid, void **ppUnk) override
    { auto dx = query<IDXGISwapChain1>(); if (!dx) return E_NOINTERFACE; return dx->GetCoreWindow(refiid, ppUnk); }
    BOOL STDMETHODCALLTYPE IsTemporaryMonoSupported() override
    { auto dx = query<IDXGISwapChain1>(); if (!dx) return 0; return dx->IsTemporaryMonoSupported(); }
    HRESULT STDMETHODCALLTYPE GetRestrictToOutput(IDXGIOutput **ppRestrictToOutput) override
    { auto dx = query<IDXGISwapChain1>(); if (!dx) return E_NOINTERFACE; return dx->GetRestrictToOutput(ppRestrictToOutput); }
    HRESULT STDMETHODCALLTYPE SetBackgroundColor(const DXGI_RGBA *pColor) override
    { auto dx = query<IDXGISwapChain1>(); if (!dx) return E_NOINTERFACE; return dx->SetBackgroundColor(pColor); }
    HRESULT STDMETHODCALLTYPE GetBackgroundColor(DXGI_RGBA *pColor) override
    { auto dx = query<IDXGISwapChain1>(); if (!dx) return E_NOINTERFACE; return dx->GetBackgroundColor(pColor); }
    HRESULT STDMETHODCALLTYPE SetRotation(DXGI_MODE_ROTATION Rotation) override
    { auto dx = query<IDXGISwapChain1>(); if (!dx) return E_NOINTERFACE; return dx->SetRotation(Rotation); }
    HRESULT STDMETHODCALLTYPE GetRotation(DXGI_MODE_ROTATION *pRotation) override
    { auto dx = query<IDXGISwapChain1>(); if (!dx) return E_NOINTERFACE; return dx->GetRotation(pRotation); }
    HRESULT STDMETHODCALLTYPE SetSourceSize(UINT width, UINT height) override
    { auto dx = query<IDXGISwapChain2>(); if (!dx) return E_NOINTERFACE; return dx->SetSourceSize(width, height); }
    HRESULT STDMETHODCALLTYPE GetSourceSize(UINT *width, UINT *height) override
    { auto dx = query<IDXGISwapChain2>(); if (!dx) return E_NOINTERFACE; return dx->GetSourceSize(width, height); }
    HRESULT STDMETHODCALLTYPE SetMaximumFrameLatency(UINT max_latency) override
    { auto dx = query<IDXGISwapChain2>(); if (!dx) return E_NOINTERFACE; return dx->SetMaximumFrameLatency(max_latency); }
    HRESULT STDMETHODCALLTYPE GetMaximumFrameLatency(UINT *max_latency) override
    { auto dx = query<IDXGISwapChain2>(); if (!dx) return E_NOINTERFACE; return dx->GetMaximumFrameLatency(max_latency); }
    HANDLE STDMETHODCALLTYPE GetFrameLatencyWaitableObject() override
    { auto dx = query<IDXGISwapChain2>(); if (!dx) return 0; return dx->GetFrameLatencyWaitableObject(); }
    HRESULT STDMETHODCALLTYPE SetMatrixTransform(const DXGI_MATRIX_3X2_F *matrix) override
    { auto dx = query<IDXGISwapChain2>(); if (!dx) return E_NOINTERFACE; return dx->SetMatrixTransform(matrix); }
    HRESULT STDMETHODCALLTYPE GetMatrixTransform(DXGI_MATRIX_3X2_F *matrix) override
    { auto dx = query<IDXGISwapChain2>(); if (!dx) return E_NOINTERFACE; return dx->GetMatrixTransform(matrix); }
    UINT STDMETHODCALLTYPE GetCurrentBackBufferIndex() override
    { auto dx = query<IDXGISwapChain3>(); if (!dx) return 0; return dx->GetCurrentBackBufferIndex(); }
    HRESULT STDMETHODCALLTYPE CheckColorSpaceSupport(DXGI_COLOR_SPACE_TYPE colour_space, UINT *colour_space_support) override
    { auto dx = query<IDXGISwapChain3>(); if (!dx) return E_NOINTERFACE; return dx->CheckColorSpaceSupport(colour_space, colour_space_support); }
    HRESULT STDMETHODCALLTYPE SetColorSpace1(DXGI_COLOR_SPACE_TYPE colour_space) override
    { auto dx = query<IDXGISwapChain3>(); if (!dx) return E_NOINTERFACE; return dx->SetColorSpace1(colour_space); }
    DECLSPEC_CHPE_PATCHABLE HRESULT STDMETHODCALLTYPE ResizeBuffers1(UINT buffer_count, UINT width, UINT height, DXGI_FORMAT format, UINT flags, const UINT *node_mask, IUnknown *const *present_queue) override
    { auto dx = query<IDXGISwapChain3>(); if (!dx) return E_NOINTERFACE; return dx->ResizeBuffers1(buffer_count, width, height, format, flags, node_mask, present_queue); }
    HRESULT STDMETHODCALLTYPE SetHDRMetaData(DXGI_HDR_METADATA_TYPE type, UINT size, void *metadata) override
    { auto dx = query<IDXGISwapChain4>(); if (!dx) return E_NOINTERFACE; return dx->SetHDRMetaData(type, size, metadata); }
