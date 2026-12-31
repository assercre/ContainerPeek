#pragma once
#include <Windows.h>
#include <filesystem>
#include <string>

namespace peek {
// A preload-native mod need not be registered with LeviLamina. Resolve its
// settings beside the loaded image, never from another instance or the CWD.
inline std::filesystem::path preloadedModMenuConfig() {
    auto image=GetModuleHandleW(L"ModMenuBE.dll");
    if(!image)return {};
    std::wstring path(32768,L'\0');
    auto n=GetModuleFileNameW(image,path.data(),static_cast<DWORD>(path.size()));
    if(!n || n>=path.size())return {};
    path.resize(n);
    auto binary=std::filesystem::path(path);
    if(!binary.is_absolute())return {};
    return binary.parent_path()/"config"/"config.json";
}
}
