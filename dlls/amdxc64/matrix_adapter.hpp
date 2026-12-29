// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <atomic>
// Private, single-device Cube adapter. The shader cache validates every
// translation before enabling these interfaces. No other Wine app sees them.
// ABI reference: GE-Proton wine-wayland patches 0035, 0036 and 0219.
namespace cube402 {
inline std::atomic<bool> ready{false};
constexpr GUID factoryId{0x014937ec,0x9288,0x446f,{0xa9,0xac,0xd7,0x5a,0x8e,0x3a,0x98,0x4f}};
constexpr GUID deviceId{0xf714e11a,0xb54e,0x4e0f,{0xab,0xc5,0xdf,0x58,0xb1,0x81,0x33,0xd1}};
constexpr GUID intrinsicsId{0xba019d53,0xccab,0x4cbd,{0xb5,0x6a,0x72,0x30,0xed,0x43,0x30,0xad}};

// Immutable objects with module lifetime, used only while this private DLL is loaded.
template<const GUID& Id> struct Root: IUnknown {
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override {
    if(!out)return E_POINTER;
    *out=nullptr;
    if(!IsEqualGUID(id,IID_IUnknown) && !IsEqualGUID(id,Id))return E_NOINTERFACE;
    *out=static_cast<IUnknown*>(this);AddRef();return S_OK;
 }
 ULONG STDMETHODCALLTYPE AddRef() override {return 2;}
 ULONG STDMETHODCALLTYPE Release() override {return 1;}
};
struct Intrinsics: Root<intrinsicsId> {
 virtual HRESULT STDMETHODCALLTYPE GetInfo(void*) {return E_NOTIMPL;}
 virtual HRESULT STDMETHODCALLTYPE CheckSupport(unsigned op) {
    fprintf(stderr,"FG402_INTRINSIC op=%u\n",op);
    return ready.load()&&(op==31||op==32)?S_OK:E_NOTIMPL;
 }
 virtual HRESULT STDMETHODCALLTYPE Enable() {
    if(!ready.load())return E_FAIL;
    fprintf(stderr,"FG402_INTRINSIC enabled=1\n");return S_OK;
 }
};
struct WaveShape {
 SIZE_T m,n,k;
 ULONG a,b,accumulator,result;
 BOOL saturate;
};
static_assert(sizeof(WaveShape)==48);
struct Device: Root<deviceId> {
 // Slots 3..15 of IAmdExtD3DDevice8. No extended pipeline creation.
 virtual HRESULT STDMETHODCALLTYPE Graphics(const void*,const void*,REFIID,void**) {return E_NOTIMPL;}
 virtual void STDMETHODCALLTYPE Push(void*,const char*) {}
 virtual void STDMETHODCALLTYPE Pop(void*) {}
 virtual void STDMETHODCALLTYPE Marker(void*,const char*) {}
 virtual HRESULT STDMETHODCALLTYPE Feature(unsigned,void*,SIZE_T) {return E_NOTIMPL;}
 virtual HRESULT STDMETHODCALLTYPE Compute(const void*,const void*,REFIID,void**) {return E_NOTIMPL;}
 virtual HRESULT STDMETHODCALLTYPE Pipeline(const void*,const void*,REFIID,void**) {return E_NOTIMPL;}
 virtual void STDMETHODCALLTYPE Topology(void*,unsigned) {}
 virtual HRESULT STDMETHODCALLTYPE Elf(void*,REFIID,void**) {return E_NOTIMPL;}
 virtual void STDMETHODCALLTYPE Arguments(void*,ULONG,ULONG,const void*) {}
 virtual void STDMETHODCALLTYPE RuntimeVersion(ULONG* n) {if(n)*n=0;}
 virtual void STDMETHODCALLTYPE BinaryVersion(ULONG* n) {if(n)*n=0;}
 virtual HRESULT STDMETHODCALLTYPE Cross(const void*,REFIID,void**) {return E_NOTIMPL;}
 virtual HRESULT STDMETHODCALLTYPE GetWaveMatrixProperties(SIZE_T* count,WaveShape* out) {
    if(!ready.load()||!count)return E_INVALIDARG;
    if(out && !*count)return E_INVALIDARG;
    *count=1;
    if(out)*out={16,16,16,11,11,1,1,FALSE};
    fprintf(stderr,"FG402_MATRIX available=1 output=%u\n",unsigned(out!=nullptr));
    return S_OK;
 }
};
struct Factory: Root<factoryId> {
 virtual HRESULT STDMETHODCALLTYPE CreateInterface(IUnknown*,REFIID id,void** out) {
    if(!out)return E_POINTER;
    *out=nullptr;
    if(!ready.load())return E_NOINTERFACE;
    static Device device;
    static Intrinsics ops;
    if(IsEqualGUID(id,deviceId))return device.QueryInterface(id,out);
    if(IsEqualGUID(id,intrinsicsId))return ops.QueryInterface(id,out);
    fprintf(stderr,"FG402_UNSUPPORTED request=%08lx\n",id.Data1);
    return E_NOINTERFACE;
 }
};
}
extern "C" __declspec(dllexport) BOOL WINAPI WfCubeEnableTranslatedFp8(){
 OSVERSIONINFOW os{};os.dwOSVersionInfoSize=sizeof(os);
 auto read=reinterpret_cast<LONG(WINAPI*)(OSVERSIONINFOW*)>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"RtlGetVersion"));
 if(!read||read(&os)||os.dwBuildNumber<22000)return FALSE;
 fprintf(stderr,"FG402_TRANSLATION os=%lu\n",os.dwBuildNumber);
 cube402::ready.store(true);
 return TRUE;
}
