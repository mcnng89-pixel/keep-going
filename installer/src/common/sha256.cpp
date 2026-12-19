// sha256.cpp — 公开领域算法实现
#include "sha256.h"
#include "util.h"

namespace kg {

static unsigned int rotr(unsigned int x, int n) { return (x >> n) | (x << (32 - n)); }

static const unsigned int K[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};

void Sha256::init() {
    h[0]=0x6a09e667; h[1]=0xbb67ae85; h[2]=0x3c6ef372; h[3]=0xa54ff53a;
    h[4]=0x510e527f; h[5]=0x9b05688c; h[6]=0x1f83d9ab; h[7]=0x5be0cd19;
    total = 0;
}
void Sha256::block(const unsigned char* p) {
    unsigned int w[64];
    for (int i = 0; i < 16; ++i)
        w[i] = (p[i*4]<<24)|(p[i*4+1]<<16)|(p[i*4+2]<<8)|p[i*4+3];
    for (int i = 16; i < 64; ++i) {
        unsigned int s0 = rotr(w[i-15],7)^rotr(w[i-15],18)^(w[i-15]>>3);
        unsigned int s1 = rotr(w[i-2],17)^rotr(w[i-2],19)^(w[i-2]>>10);
        w[i] = w[i-16]+s0+w[i-7]+s1;
    }
    unsigned int a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],hh=h[7];
    for (int i = 0; i < 64; ++i) {
        unsigned int S1 = rotr(e,6)^rotr(e,11)^rotr(e,25);
        unsigned int ch = (e&f)^((~e)&g);
        unsigned int t1 = hh+S1+ch+K[i]+w[i];
        unsigned int S0 = rotr(a,2)^rotr(a,13)^rotr(a,22);
        unsigned int maj = (a&b)^(a&c)^(b&c);
        unsigned int t2 = S0+maj;
        hh=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
    }
    h[0]+=a; h[1]+=b; h[2]+=c; h[3]+=d; h[4]+=e; h[5]+=f; h[6]+=g; h[7]+=hh;
}
void Sha256::update(const void* data, size_t len) {
    const unsigned char* p = (const unsigned char*)data;
    while (len > 0) {
        size_t used = (size_t)(total % 64);
        size_t take = 64 - used;
        if (take > len) take = len;
        memcpy(buf + used, p, take);
        total += take; p += take; len -= take;
        if (total % 64 == 0) block(buf);
    }
}
void Sha256::final(unsigned char out[32]) {
    unsigned long long bits = total * 8;
    unsigned char pad = 0x80;
    update(&pad, 1);
    unsigned char zero = 0;
    while (total % 64 != 56) update(&zero, 1);
    unsigned char lenb[8];
    for (int i = 0; i < 8; ++i) lenb[i] = (unsigned char)(bits >> (56 - i*8));
    update(lenb, 8);
    for (int i = 0; i < 8; ++i) {
        out[i*4]   = (unsigned char)(h[i] >> 24);
        out[i*4+1] = (unsigned char)(h[i] >> 16);
        out[i*4+2] = (unsigned char)(h[i] >> 8);
        out[i*4+3] = (unsigned char)(h[i]);
    }
}
std::string Sha256::hex(const unsigned char* d, size_t n) {
    static const char* t = "0123456789abcdef";
    std::string s;
    s.reserve(n*2);
    for (size_t i = 0; i < n; ++i) { s += t[d[i] >> 4]; s += t[d[i] & 15]; }
    return s;
}
std::string Sha256::ofBytes(const void* data, size_t len) {
    Sha256 s;
    s.update(data, len);
    unsigned char d[32];
    s.final(d);
    return hex(d, 32);
}
std::string Sha256::ofFile(const std::wstring& path) {
    std::vector<unsigned char> data;
    if (!readFile(path, data)) return "";
    return ofBytes(data.data(), data.size());
}

} // namespace kg
