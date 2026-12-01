#include "service.h"

#include <new>
#include <wrl/implements.h>

using Microsoft::WRL::ClassicCom;
using Microsoft::WRL::Make;
using Microsoft::WRL::RuntimeClass;
using Microsoft::WRL::RuntimeClassFlags;

HMODULE module = nullptr;
static LONG references = 0;

void RetainModule() { InterlockedIncrement(&references); }
void ReleaseModule() { InterlockedDecrement(&references); }

namespace {

class ClassFactory final : public RuntimeClass<RuntimeClassFlags<ClassicCom>, IClassFactory> {
public:
    ClassFactory() { RetainModule(); }
    ~ClassFactory() { ReleaseModule(); }

    STDMETHODIMP CreateInstance(IUnknown *outer, REFIID iid, void **object) override {
        if (!object) return E_POINTER;
        *object = nullptr;
        return outer ? CLASS_E_NOAGGREGATION : CreateTextService(iid, object);
    }

    STDMETHODIMP LockServer(BOOL lock) override {
        if (lock) RetainModule(); else ReleaseModule();
        return S_OK;
    }
};

} // namespace

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        module = instance;
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}

extern "C" HRESULT WINAPI DllCanUnloadNow() {
    return InterlockedCompareExchange(&references, 0, 0) == 0 ? S_OK : S_FALSE;
}

extern "C" HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID iid, void **object) {
    if (!object) return E_POINTER;
    *object = nullptr;
    if (clsid != kServiceId) return CLASS_E_CLASSNOTAVAILABLE;
    auto factory = Make<ClassFactory>();
    return factory ? factory.CopyTo(iid, object) : E_OUTOFMEMORY;
}

extern "C" HRESULT WINAPI DllRegisterServer() {
    try {
        return RegisterTextService();
    } catch (const std::bad_alloc &) {
        return E_OUTOFMEMORY;
    }
}

extern "C" HRESULT WINAPI DllUnregisterServer() {
    try {
        return UnregisterTextService();
    } catch (const std::bad_alloc &) {
        return E_OUTOFMEMORY;
    }
}
