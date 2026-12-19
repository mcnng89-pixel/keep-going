// resource.cpp
#include "resource.h"
#include <vector>

namespace kg {

static std::vector<unsigned char> loadRes(HMODULE mod, const wchar_t* name, const wchar_t* type) {
    std::vector<unsigned char> out;
    HRSRC h = FindResourceW(mod, name, type);
    if (!h) return out;
    HGLOBAL g = LoadResource(mod, h);
    if (!g) return out;
    DWORD size = SizeofResource(mod, h);
    const void* p = LockResource(g);
    if (p && size) out.assign((const unsigned char*)p, (const unsigned char*)p + size);
    return out;
}
std::string loadTextResource(HMODULE mod, const wchar_t* name) {
    auto v = loadRes(mod, name, RT_RCDATA);
    return std::string(v.empty() ? "" : (const char*)v.data(), v.size());
}
std::vector<unsigned char> loadBinaryResource(HMODULE mod, const wchar_t* name) {
    return loadRes(mod, name, RT_RCDATA);
}

} // namespace kg
