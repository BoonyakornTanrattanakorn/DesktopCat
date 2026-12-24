#include <cstdio>
#include "win.h"

namespace dc {

static std::wstring widen(const std::string& s) { return std::wstring(s.begin(), s.end()); }

std::vector<unsigned char> loadAsset(AssetKind kind, const std::string& name) {
    std::vector<unsigned char> data;
    const bool sprite = kind == AssetKind::Sprite;

    wchar_t exe[MAX_PATH] = L"";
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring path = exe;
    path.resize(path.find_last_of(L'\\') + 1);
    path += sprite ? L"assets\\sprites\\" : L"assets\\sounds\\";
    path += widen(name) + (sprite ? L".png" : L".wav");
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") == 0 && f) {
        fseek(f, 0, SEEK_END);
        long size = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (size > 0) {
            data.resize(static_cast<size_t>(size));
            data.resize(fread(data.data(), 1, data.size(), f));
        }
        fclose(f);
        if (!data.empty()) return data;
    }

    const std::wstring res = (sprite ? L"SPR_" : L"SND_") + widen(name);
    if (HRSRC h = FindResourceW(nullptr, res.c_str(), RT_RCDATA)) {
        if (HGLOBAL g = LoadResource(nullptr, h)) {
            auto* p = static_cast<const unsigned char*>(LockResource(g));
            data.assign(p, p + SizeofResource(nullptr, h));
        }
    }
    return data;
}

}  // namespace dc
