/*
 * DXGI adapters own their COM interfaces. Provider objects are never modified.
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
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <new>
#include "state.h"
using Microsoft::WRL::ComPtr;

static bool factory_iid(REFIID id)
{
    return id==__uuidof(IDXGIFactory) || id==__uuidof(IDXGIFactory1) ||
           id==__uuidof(IDXGIFactory2) || id==__uuidof(IDXGIFactory3) ||
           id==__uuidof(IDXGIFactory4) || id==__uuidof(IDXGIFactory5) ||
           id==__uuidof(IDXGIFactory6) || id==__uuidof(IDXGIFactory7);
}

static bool chain_iid(REFIID id)
{
    return id==__uuidof(IDXGIDeviceSubObject) || id==__uuidof(IDXGISwapChain) ||
           id==__uuidof(IDXGISwapChain1) || id==__uuidof(IDXGISwapChain2) ||
           id==__uuidof(IDXGISwapChain3) || id==__uuidof(IDXGISwapChain4);
}

template<class T, class Self, bool (*supports)(REFIID)>
struct Adapter : T
{
    LONG refs=1;
    IUnknown *original;
    explicit Adapter(IUnknown *source): original(source) {}
    ~Adapter() { original->Release(); }
    template<class V> ComPtr<V> query()
    {
        ComPtr<V> p;
        original->QueryInterface(IID_PPV_ARGS(&p));
        return p;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void **out) override
    {
        if (!out) return E_POINTER;
        *out=nullptr;
        if (id!=__uuidof(IUnknown))
        {
            HRESULT hr=original->QueryInterface(id,out);
            if (FAILED(hr) || !*out || (!supports(id) && id!=__uuidof(IDXGIObject))) return hr;
            static_cast<IUnknown *>(*out)->Release();
        }
        *out=static_cast<T *>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&refs); }
    ULONG STDMETHODCALLTYPE Release() override
    {
        ULONG left=InterlockedDecrement(&refs);
        if (!left) delete static_cast<Self *>(this);
        return left;
    }
};

static UINT64 signal_layer(HWND window, UINT64 serial, UINT mode)
{
    DWORD pid=0, saved=GetLastError();
    UINT64 result=0;
    struct { UINT64 serial; UINT mode, version; } arg={serial,mode,1};
    static_assert(sizeof(arg)==16);
    if (window && GetWindowThreadProcessId(window,&pid) && pid==GetCurrentProcessId())
    {
        if (HDC dc=GetDC(window))
        {
            if (ExtEscape(dc,0x48445631,sizeof(arg),reinterpret_cast<const char *>(&arg),
                          sizeof(result),reinterpret_cast<char *>(&result))<=0) result=0;
            ReleaseDC(window,dc);
        }
    }
    SetLastError(saved);
    return result;
}

struct Chain final : Adapter<IDXGISwapChain4,Chain,chain_iid>
{
    HWND window;
    UINT64 serial;
    LONG mode=0;
    SRWLOCK lock=SRWLOCK_INIT;
    Transitions changes;
    explicit Chain(IUnknown *source,HWND w,UINT64 key): Adapter(source),window(w),serial(key) {}
    ~Chain() { if (changes.issued) signal_layer(window,serial,3); }
    template<class Call> HRESULT present(UINT interval,UINT flags,Call invoke)
    {
        if (interval>4 || (flags & DXGI_PRESENT_TEST)) return invoke(interval);
        LONG next=interval ? 2 : 1;
        const UINT delivered=metal_interval(interval,flags,true);
        if (InterlockedCompareExchange(&mode,next,next)==next) return invoke(delivered);
        AcquireSRWLockExclusive(&lock);
        InterlockedExchange(&mode,0);
        auto id=changes.start();
        bool sent=signal_layer(window,serial,next)==serial;
        ReleaseSRWLockExclusive(&lock);
        HRESULT hr=invoke(sent ? delivered : interval);
        AcquireSRWLockExclusive(&lock);
        if (changes.finish(id,next,sent && hr==S_OK))
        {
            unsigned final=changes.confirmed;
            if (id!=changes.issued || !sent || hr!=S_OK)
                if (signal_layer(window,serial,final ? final : 3)!=serial) final=0;
            InterlockedExchange(&mode,final);
        }
        ReleaseSRWLockExclusive(&lock);
        return hr;
    }
    HRESULT STDMETHODCALLTYPE Present(UINT interval,UINT flags) override
    {
        auto dx=query<IDXGISwapChain>();
        if (!dx) return E_NOINTERFACE;
        auto call=[&](UINT n){return dx->Present(n,flags);};
        return present(interval,flags,call);
    }
    HRESULT STDMETHODCALLTYPE Present1(UINT interval,UINT flags,const DXGI_PRESENT_PARAMETERS *params) override
    {
        auto dx=query<IDXGISwapChain1>();
        if (!dx) return E_NOINTERFACE;
        auto call=[&](UINT n){return dx->Present1(n,flags,params);};
        return present(interval,flags,call);
    }
#include "IDXGISwapChain4.inc"
};

static Creation *creating;
static SRWLOCK creation_lock=SRWLOCK_INIT;

extern "C" __declspec(dllexport) void __cdecl HederaBegin(Creation *c,HWND w)
{
    AcquireSRWLockExclusive(&creation_lock);
    c->start(creating,w);
    ReleaseSRWLockExclusive(&creation_lock);
    c->before=signal_layer(w,0,0);
}

template<class T> static void wrap(Creation *c,T **out)
{
    HWND w=static_cast<HWND>(c->window);
    UINT64 current=(w && out && *out) ? signal_layer(w,0,0) : 0;
    AcquireSRWLockExclusive(&creation_lock);
    UINT64 serial=c->finish(creating,current);
    ReleaseSRWLockExclusive(&creation_lock);
    if (serial)
        if (auto *chain=new(std::nothrow) Chain(*out,w,serial)) *out=chain;
}

extern "C" __declspec(dllexport) void __cdecl HederaChain(Creation *c,IDXGISwapChain **out)
{
    wrap(c,out);
}

struct Factory final : Adapter<IDXGIFactory7,Factory,factory_iid>
{
    explicit Factory(IUnknown *source):Adapter(source) {}
    HRESULT STDMETHODCALLTYPE CreateSwapChain(IUnknown *device,DXGI_SWAP_CHAIN_DESC *desc,IDXGISwapChain **out) override
    {
        auto dx=query<IDXGIFactory>();
        if (!dx) return E_NOINTERFACE;
        Creation c;
        HederaBegin(&c,desc ? desc->OutputWindow : nullptr);
        HRESULT hr=dx->CreateSwapChain(device,desc,out);
        wrap(&c,SUCCEEDED(hr) ? out : nullptr);
        return hr;
    }
    HRESULT STDMETHODCALLTYPE CreateSwapChainForHwnd(IUnknown *device,HWND w,const DXGI_SWAP_CHAIN_DESC1 *desc,
        const DXGI_SWAP_CHAIN_FULLSCREEN_DESC *full,IDXGIOutput *output,IDXGISwapChain1 **out) override
    {
        auto dx=query<IDXGIFactory2>();
        if (!dx) return E_NOINTERFACE;
        Creation c;
        HederaBegin(&c,w);
        HRESULT hr=dx->CreateSwapChainForHwnd(device,w,desc,full,output,out);
        wrap(&c,SUCCEEDED(hr) ? out : nullptr);
        return hr;
    }
#include "IDXGIFactory7.inc"
};

static HRESULT factory(HRESULT hr,REFIID id,void **out)
{
    if (SUCCEEDED(hr) && out && *out && (factory_iid(id) || id==__uuidof(IDXGIObject) || id==__uuidof(IUnknown)))
        if (auto *p=new(std::nothrow) Factory(static_cast<IUnknown *>(*out))) *out=static_cast<IDXGIFactory7 *>(p);
    return hr;
}
extern "C" __declspec(dllexport) HRESULT WINAPI HederaFactory(REFIID id,void **out)
{ return factory(CreateDXGIFactory(id,out),id,out); }
extern "C" __declspec(dllexport) HRESULT WINAPI HederaFactory1(REFIID id,void **out)
{ return factory(CreateDXGIFactory1(id,out),id,out); }
extern "C" __declspec(dllexport) HRESULT WINAPI HederaFactory2(UINT flags,REFIID id,void **out)
{ return factory(CreateDXGIFactory2(flags,id,out),id,out); }
