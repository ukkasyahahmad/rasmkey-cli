#include "service.h"

#include <array>
#include <string>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;

namespace {

std::wstring ClassKey() {
    std::array<wchar_t, 39> id{};
    StringFromGUID2(kServiceId, id.data(), static_cast<int>(id.size()));
    return std::wstring(L"Software\\Classes\\CLSID\\") + id.data();
}

HRESULT RegisterComServer(const wchar_t *path) {
    const auto key = ClassKey() + L"\\InprocServer32";
    const auto size = static_cast<DWORD>((wcslen(path) + 1) * sizeof(wchar_t));
    auto status = RegSetKeyValueW(HKEY_LOCAL_MACHINE, key.c_str(), nullptr, REG_SZ, path, size);
    if (status == ERROR_SUCCESS) {
        constexpr wchar_t model[] = L"Apartment";
        status = RegSetKeyValueW(HKEY_LOCAL_MACHINE, key.c_str(), L"ThreadingModel", REG_SZ,
                                 model, sizeof(model));
    }
    return HRESULT_FROM_WIN32(status);
}

HRESULT RegisterProfile(bool install) {
    ComPtr<ITfInputProcessorProfiles> profiles;
    HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(&profiles));
    if (FAILED(hr)) {
        return hr;
    }
    if (!install) {
        profiles->RemoveLanguageProfile(kServiceId, kArabic, kProfileId);
        return profiles->Unregister(kServiceId);
    }

    hr = profiles->Register(kServiceId);
    if (SUCCEEDED(hr)) {
        hr = profiles->AddLanguageProfile(kServiceId, kArabic, kProfileId, kName,
                                          static_cast<ULONG>(std::size(kName) - 1), nullptr, 0, 0);
    }
    if (SUCCEEDED(hr)) {
        hr = profiles->EnableLanguageProfileByDefault(kServiceId, kArabic, kProfileId, TRUE);
    }
    return hr;
}

HRESULT RegisterCategory(bool install) {
    ComPtr<ITfCategoryMgr> category;
    const auto hr = CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
                                    IID_PPV_ARGS(&category));
    if (FAILED(hr)) {
        return hr;
    }
    return install
        ? category->RegisterCategory(kServiceId, GUID_TFCAT_TIP_KEYBOARD, kServiceId)
        : category->UnregisterCategory(kServiceId, GUID_TFCAT_TIP_KEYBOARD, kServiceId);
}

// regsvr32 may enter with COM already initialized.
class ComApartment {
public:
    ComApartment() : status_(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)) {}
    ~ComApartment() { if (SUCCEEDED(status_)) CoUninitialize(); }
    HRESULT status() const { return status_ == RPC_E_CHANGED_MODE ? S_OK : status_; }

private:
    HRESULT status_;
};

void UnregisterOwnedEntries() {
    RegisterCategory(false);
    RegisterProfile(false);
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, ClassKey().c_str());
}

} // namespace

HRESULT RegisterTextService() {
    ComApartment apartment;
    if (FAILED(apartment.status())) {
        return apartment.status();
    }

    std::array<wchar_t, 32768> path{};
    const DWORD length = GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
    if (length == 0 || length >= path.size()) {
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }
    HRESULT hr = RegisterComServer(path.data());
    if (SUCCEEDED(hr)) hr = RegisterProfile(true);
    if (SUCCEEDED(hr)) hr = RegisterCategory(true);
    if (FAILED(hr)) UnregisterOwnedEntries();
    return hr;
}

HRESULT UnregisterTextService() {
    ComApartment apartment;
    if (FAILED(apartment.status())) {
        return apartment.status();
    }
    RegisterCategory(false);
    RegisterProfile(false);
    const auto status = RegDeleteTreeW(HKEY_LOCAL_MACHINE, ClassKey().c_str());
    return status == ERROR_FILE_NOT_FOUND ? S_OK : HRESULT_FROM_WIN32(status);
}
