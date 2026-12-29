// SPDX-License-Identifier: GPL-3.0-only
// WineForge-Internal: amd-frame-generation.
// No driver provider override. The pinned SDK owns the MLFG context.
#include <windows.h>
#include <unknwn.h>
#include <cstdio>
#include "matrix_adapter.hpp"
extern "C" __declspec(dllexport) HRESULT __cdecl AmdExtD3DCreateInterface(IUnknown*,REFIID id,void** out){
    if(!out)return E_POINTER;
    *out=nullptr;
    if(!IsEqualGUID(id,cube402::factoryId))return E_NOINTERFACE;
    static cube402::Factory factory;
    return factory.QueryInterface(id,out);
}
