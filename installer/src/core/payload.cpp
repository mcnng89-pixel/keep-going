// payload.cpp — miniz 解压实现
#include "payload.h"
#include "../common/util.h"

#define MINIZ_NO_STDIO
#define MINIZ_NO_ARCHIVE_WRITING_APIS
#include "../../third_party/miniz.h"

namespace kg {

Payload::~Payload() {
    if (zip_) {
        mz_zip_reader_end((mz_zip_archive*)zip_);
        delete (mz_zip_archive*)zip_;
        zip_ = nullptr;
    }
}

bool Payload::open() {
    if (loaded_) return true;
    std::wstring self = exePath();
    std::vector<unsigned char> all;
    if (!readFile(self, all)) { lastErr_ = "无法读取安装程序文件本身"; return false; }
    if (all.size() < 22 + 4) { lastErr_ = "文件过小，未包含载荷"; return false; }

    // 从尾部反查 EOCD（0x06054b50），最多回退 64KB + 22B（含注释）
    size_t scanEnd = all.size() >= 22 ? all.size() - 22 : 0;
    size_t scanStart = scanEnd > 65557 ? scanEnd - 65557 : 0;
    long long eocd = -1;
    for (long long i = (long long)scanEnd; i >= (long long)scanStart; --i) {
        if (all[i] == 0x50 && all[i+1] == 0x4b && all[i+2] == 0x05 && all[i+3] == 0x06) {
            unsigned short comment = (unsigned short)(all[i+20] | (all[i+21] << 8));
            if ((size_t)i + 22 + comment <= all.size()) { eocd = i; break; }
        }
    }
    if (eocd < 0) { lastErr_ = "未找到内嵌载荷（payload.zip）"; return false; }

    unsigned long long cdSize = (unsigned int)(all[eocd+12]) | ((unsigned int)all[eocd+13] << 8) |
                                ((unsigned int)all[eocd+14] << 16) | ((unsigned int)all[eocd+15] << 24);
    unsigned long long cdOff  = (unsigned int)(all[eocd+16]) | ((unsigned int)all[eocd+17] << 8) |
                                ((unsigned int)all[eocd+18] << 16) | ((unsigned int)all[eocd+19] << 24);
    unsigned short comment = (unsigned short)(all[eocd+20] | (all[eocd+21] << 8));
    unsigned long long zipEnd = eocd + 22 + comment;
    unsigned long long zipStart = zipEnd - cdSize - cdOff;
    if (zipStart > zipEnd || zipEnd > all.size()) { lastErr_ = "载荷偏移异常"; return false; }

    buf_.assign(all.begin() + (size_t)zipStart, all.begin() + (size_t)zipEnd);
    auto* z = new mz_zip_archive();
    memset(z, 0, sizeof(*z));
    if (!mz_zip_reader_init_mem(z, buf_.data(), buf_.size(), 0)) {
        delete z;
        lastErr_ = "载荷 ZIP 初始化失败";
        return false;
    }
    zip_ = z;
    loaded_ = true;
    return true;
}

int Payload::entryCount() const {
    if (!zip_) return 0;
    return (int)mz_zip_reader_get_num_files((mz_zip_archive*)zip_);
}

bool Payload::entry(int idx, PayloadEntry& out) const {
    if (!zip_) return false;
    auto* z = (mz_zip_archive*)zip_;
    if (idx < 0 || idx >= (int)mz_zip_reader_get_num_files(z)) return false;
    mz_zip_archive_file_stat st;
    if (!mz_zip_reader_file_stat(z, (mz_uint)idx, &st)) return false;
    out.name = st.m_filename ? st.m_filename : "";
    out.size = st.m_uncomp_size;
    out.isDir = mz_zip_reader_is_file_a_directory(z, (mz_uint)idx) != 0;
    return true;
}

int Payload::findEntry(const std::string& name) const {
    if (!zip_) return -1;
    int n = entryCount();
    for (int i = 0; i < n; ++i) {
        PayloadEntry e;
        if (entry(i, e) && e.name == name) return i;
    }
    return -1;
}

bool Payload::readEntry(int idx, std::vector<unsigned char>& out) {
    if (!zip_) return false;
    auto* z = (mz_zip_archive*)zip_;
    size_t size = 0;
    void* p = mz_zip_reader_extract_to_heap(z, (mz_uint)idx, &size, 0);
    if (!p) {
        lastErr_ = "解压条目失败";
        return false;
    }
    out.assign((unsigned char*)p, (unsigned char*)p + size);
    mz_free(p);
    return true;
}

bool Payload::extractToFile(int idx, const std::wstring& dest) {
    std::vector<unsigned char> data;
    if (!readEntry(idx, data)) return false;
    if (!writeFile(dest, data.data(), data.size())) {
        lastErr_ = "写入文件失败：" + wideToUtf8(dest);
        return false;
    }
    return true;
}

int Payload::extractAll(const std::string& prefix, const std::wstring& destDir,
                        const std::function<void(const std::string&, unsigned long long, unsigned long long)>& cb,
                        std::vector<std::string>* extracted,
                        const std::function<std::wstring(const std::string&)>& router,
                        const std::function<bool()>& cancelFn,
                        const std::function<bool(const std::string&)>& skipFn) {
    if (!zip_) return 0;
    int n = entryCount();
    unsigned long long total = 0, done = 0;
    for (int i = 0; i < n; ++i) {
        PayloadEntry e;
        if (!entry(i, e)) continue;
        if (e.isDir) continue;
        if (!prefix.empty() && e.name.compare(0, prefix.size(), prefix) != 0) continue;
        total += e.size;
    }
    int count = 0;
    for (int i = 0; i < n; ++i) {
        if (cancelFn && cancelFn()) break;
        PayloadEntry e;
        if (!entry(i, e)) continue;
        if (e.isDir) continue;
        if (!prefix.empty() && e.name.compare(0, prefix.size(), prefix) != 0) continue;
        std::string rel = e.name;
        if (skipFn && skipFn(rel)) {        // 有意跳过（如升级时保留用户文件）
            done += e.size;
            if (cb) cb(rel, done, total);
            continue;
        }
        std::wstring wrel = replaceAll(utf8ToWide(rel), L"/", L"\\");
        std::wstring dest = router ? router(rel) : combine(destDir, wrel);
        if (!extractToFile(i, dest)) return count;
        done += e.size;
        if (extracted) extracted->push_back(rel);
        ++count;
        if (cb) cb(rel, done, total);
    }
    return count;
}

} // namespace kg
