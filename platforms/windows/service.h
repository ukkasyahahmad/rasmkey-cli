#pragma once

#include <windows.h>
#include <msctf.h>

inline constexpr CLSID kServiceId{
    0xd74256dc, 0xee60, 0x4e76, {0x84, 0xdc, 0x1b, 0x39, 0xc5, 0x56, 0x3b, 0x62}};
inline constexpr GUID kProfileId{
    0xfa34b523, 0xdd68, 0x4b46, {0x92, 0x63, 0x5d, 0xfb, 0x84, 0x77, 0xf1, 0xb8}};
inline constexpr LANGID kArabic = MAKELANGID(LANG_ARABIC, SUBLANG_ARABIC_SAUDI_ARABIA);
inline constexpr wchar_t kName[] = L"RasmKey";

extern HMODULE module;
void RetainModule();
void ReleaseModule();

HRESULT CreateTextService(REFIID iid, void **object);
HRESULT RegisterTextService();
HRESULT UnregisterTextService();
