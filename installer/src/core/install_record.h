// install_record.h — 安装记录（卸载器据此精确删除；Node.js 归属校验依据）
#pragma once
#include <string>
#include <vector>
#include "../common/util.h"

namespace kg {

struct NodeRecord {
    std::string source;                    // bundled | system | skip
    std::string osId;                      // 安装时的系统版本键（windows7/10/…）
    std::wstring path;                     // Node 根目录（bundled 时）
    std::wstring exe;                      // node.exe 全路径
    std::string version;                   // 实测版本
    std::string fileListHash;              // 清单哈希（用于卸载前归属校验）
    std::vector<std::string> fileList;     // bundled 时相对 node 根目录的文件清单
};

struct InstallRecord {
    int schemaVersion = 1;
    std::string appName, appVersion, installerVersion, buildProfile;
    std::wstring installDir;
    std::wstring installedAt;
    std::string markerToken;               // 与 node 目录中的标记文件一致
    NodeRecord node;
    std::vector<std::pair<std::string, unsigned long long>> files; // rel('\')+size
    std::vector<std::wstring> shortcuts;
    std::vector<std::string> registryKeys;

    static std::wstring recordDirOf(const std::wstring& installDir, const std::string& recordDirName);
    static std::wstring recordPathOf(const std::wstring& installDir, const std::string& recordDirName);

    bool loadFrom(const std::wstring& installDir, const std::string& recordDirName);
    bool saveTo(const std::wstring& installDir, const std::string& recordDirName) const;
    std::string toJson() const;
    static InstallRecord fromJson(const std::string& text, bool* ok);
};

} // namespace kg
