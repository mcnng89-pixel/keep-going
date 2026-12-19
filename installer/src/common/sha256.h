// sha256.h — 自包含 SHA-256（用于安装记录/文件清单校验）
#pragma once
#include <string>
#include <vector>
#include <cstddef>

namespace kg {

class Sha256 {
public:
    Sha256() { init(); }
    void init();
    void update(const void* data, size_t len);
    void final(unsigned char out[32]);
    static std::string hex(const unsigned char* d, size_t n);
    static std::string ofBytes(const void* data, size_t len);
    static std::string ofFile(const std::wstring& path); // 失败返回空串
private:
    unsigned int h[8];
    unsigned char buf[64];
    unsigned long long total;
    void block(const unsigned char* p);
};

} // namespace kg
