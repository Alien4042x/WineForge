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

#ifdef __arm64ec__
#include <stdarg.h>
#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "wingdi.h"
#include "winternl.h"
#define D3D11_NO_HELPERS
#define D3D10_NO_HELPERS
#include "d3d11.h"
#include "dxgi1_6.h"
#include "truevsync/state.h"

/* Do not import graphics DLLs into the window driver. The caller already
 * holds the selected provider. Direct export lookup avoids loader recursion. */
template<typename T> static T provider(const WCHAR *name, const char *entry)
{
    HMODULE mod = GetModuleHandleW(name);
    return mod ? reinterpret_cast<T>(RtlFindExportedRoutineByName(mod, entry)) : nullptr;
}

/* Own one QueryInterface reference for the duration of a delegated call. */
template<class V> struct Interface
{
    V *ptr = nullptr;
    explicit Interface(IUnknown *source) { source->QueryInterface(__uuidof(V), reinterpret_cast<void **>(&ptr)); }
    Interface(const Interface &) = delete;
    ~Interface() { if (ptr) ptr->Release(); }
    explicit operator bool() const { return ptr != nullptr; }
    V *operator->() const { return ptr; }
};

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
    static void *operator new(size_t len) noexcept { return HeapAlloc(GetProcessHeap(), 0, len); }
    static void operator delete(void *ptr) noexcept { HeapFree(GetProcessHeap(), 0, ptr); }
    template<class V> Interface<V> query() { return Interface<V>(original); }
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
        if (!left)
        {
            IUnknown *source = original;
            delete static_cast<Self *>(this);
            source->Release();
        }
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
    /* The compiler emits x64-callable entries for interposition while the
     * implementation stays ARM64EC. Keep Present1 and both resizes consistent. */
    DECLSPEC_CHPE_PATCHABLE HRESULT STDMETHODCALLTYPE Present(UINT interval,UINT flags) override
    {
        auto dx=query<IDXGISwapChain>();
        if (!dx) return E_NOINTERFACE;
        auto call=[&](UINT n){return dx->Present(n,flags);};
        return present(interval,flags,call);
    }
    DECLSPEC_CHPE_PATCHABLE HRESULT STDMETHODCALLTYPE Present1(UINT interval,UINT flags,const DXGI_PRESENT_PARAMETERS *params) override
    {
        auto dx=query<IDXGISwapChain1>();
        if (!dx) return E_NOINTERFACE;
        auto call=[&](UINT n){return dx->Present1(n,flags,params);};
        return present(interval,flags,call);
    }
#include "truevsync/IDXGISwapChain4.inc"
};

static Creation *creating;
static SRWLOCK creation_lock=SRWLOCK_INIT;

static void begin_creation(Creation *c,HWND w)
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
        if (auto *chain=new Chain(*out,w,serial)) *out=chain;
}

struct Factory final : Adapter<IDXGIFactory7,Factory,factory_iid>
{
    explicit Factory(IUnknown *source):Adapter(source) {}
    HRESULT STDMETHODCALLTYPE CreateSwapChain(IUnknown *device,DXGI_SWAP_CHAIN_DESC *desc,IDXGISwapChain **out) override
    {
        auto dx=query<IDXGIFactory>();
        if (!dx) return E_NOINTERFACE;
        Creation c;
        begin_creation(&c,desc ? desc->OutputWindow : nullptr);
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
        begin_creation(&c,w);
        HRESULT hr=dx->CreateSwapChainForHwnd(device,w,desc,full,output,out);
        wrap(&c,SUCCEEDED(hr) ? out : nullptr);
        return hr;
    }
#include "truevsync/IDXGIFactory7.inc"
};

static HRESULT factory(HRESULT hr,REFIID id,void **out)
{
    if (SUCCEEDED(hr) && out && *out && (factory_iid(id) || id==__uuidof(IDXGIObject) || id==__uuidof(IUnknown)))
        if (auto *p=new Factory(static_cast<IUnknown *>(*out))) *out=static_cast<IDXGIFactory7 *>(p);
    return hr;
}
extern "C" __declspec(dllexport) HRESULT WINAPI HederaFactory(REFIID id,void **out)
{
    auto create = provider<decltype(&CreateDXGIFactory)>(L"dxgi.dll", "CreateDXGIFactory");
    return create ? factory(create(id,out),id,out) : E_NOINTERFACE;
}
extern "C" __declspec(dllexport) HRESULT WINAPI HederaFactory1(REFIID id,void **out)
{
    auto create = provider<decltype(&CreateDXGIFactory1)>(L"dxgi.dll", "CreateDXGIFactory1");
    return create ? factory(create(id,out),id,out) : E_NOINTERFACE;
}
extern "C" __declspec(dllexport) HRESULT WINAPI HederaFactory2(UINT flags,REFIID id,void **out)
{
    auto create = provider<decltype(&CreateDXGIFactory2)>(L"dxgi.dll", "CreateDXGIFactory2");
    return create ? factory(create(flags,id,out),id,out) : E_NOINTERFACE;
}

extern "C" __declspec(dllexport) HRESULT WINAPI HederaDeviceChain(IDXGIAdapter *adapter,
    D3D_DRIVER_TYPE type,HMODULE sw,UINT flags,const D3D_FEATURE_LEVEL *levels,UINT count,UINT sdk,
    const DXGI_SWAP_CHAIN_DESC *desc,IDXGISwapChain **chain,ID3D11Device **device,
    D3D_FEATURE_LEVEL *selected,ID3D11DeviceContext **ctx)
{
    auto create = provider<decltype(&D3D11CreateDeviceAndSwapChain)>(L"d3d11.dll", "D3D11CreateDeviceAndSwapChain");
    if (!create) return E_NOINTERFACE;
    Creation c;
    begin_creation(&c,desc && chain ? desc->OutputWindow : nullptr);
    HRESULT hr=create(adapter,type,sw,flags,levels,count,sdk,desc,chain,device,selected,ctx);
    wrap(&c,SUCCEEDED(hr) ? chain : nullptr);
    return hr;
}

#endif /* __arm64ec__ */
