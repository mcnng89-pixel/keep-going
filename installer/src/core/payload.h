// payload.h — 从 EXE 尾部附加的 payload.zip 中解压资源
// 打包方式：build_payload.py 生成标准 ZIP，构建脚本将其附加到 EXE 末尾。
// 运行时在文件尾部反查 ZIP 结束标记（EOCD）定位压缩包起点。
#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <functional>

namespace kg {

struct PayloadEntry {
    std::string name;              // 相对路径（'/' 分隔）
    unsigned long long size = 0;
    bool isDir = false;
};

class Payload {
public:
    Payload() = default;
    ~Payload();

    bool open();                   // 打开自身 EXE 并定位尾部 ZIP
    bool loaded() const { return loaded_; }

    int entryCount() const;
    bool entry(int idx, PayloadEntry& out) const;
    int findEntry(const std::string& name) const;               // -1 未找到

    bool extractToFile(int idx, const std::wstring& dest);
    // 解压匹配前缀的全部条目。router(name)→目标目录（不提供则 destDir+相对路径）。
    // cb(name, doneBytes, totalBytes) 每完成一个文件回调；cancelFn 返回 true 时中止。
    // extracted 记录已解压条目名。返回成功条目数。
    int extractAll(const std::string& prefix, const std::wstring& destDir,
                   const std::function<void(const std::string&, unsigned long long, unsigned long long)>& cb,
                   std::vector<std::string>* extracted,
                   const std::function<std::wstring(const std::string&)>& router = {},
                   const std::function<bool()>& cancelFn = {},
                   const std::function<bool(const std::string&)>& skipFn = {});
    bool readEntry(int idx, std::vector<unsigned char>& out);
    std::string lastError() const { return lastErr_; }

private:
    bool loaded_ = false;
    void* zip_ = nullptr;          // mz_zip_archive*
    std::vector<unsigned char> buf_;
    std::string lastErr_;
};

} // namespace kg
