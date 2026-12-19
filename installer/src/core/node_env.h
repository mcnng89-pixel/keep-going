// node_env.h — Node.js 检测 / 内置安装模块
#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <functional>
#include "../common/config.h"
#include "../common/util.h"

namespace kg {

struct NodeInfo {
    bool found = false;
    std::wstring exePath;        // node.exe 全路径
    std::string version;         // 形如 "22.14.0"
    std::string source;          // path | registry | commonDirs | bundled
};

class NodeEnv {
public:
    // 运行 node --version 验证，成功解析版本返回 true
    static bool verify(const std::wstring& nodeExe, std::string& versionOut);

    // 按 runtime.json 的 checkOrder 检测系统已安装的 Node.js
    static bool detectSystem(const RuntimeConfig& rt, NodeInfo& out);

    // 选择当前系统的 Node 规则（osMap 命中 → 该规则；否则 default）
    static const NodeOsRule& selectRule(const RuntimeConfig& rt, const std::string& osId);

    // 判断版本是否落在规则允许区间 [min, max)
    static bool versionInRule(const std::string& version, const NodeOsRule& rule);

    // 将官方 node.zip（内含首层 node-vX.Y.Z-win-x64 目录）解压到 destDir，
    // 去掉首层目录。fileList 记录相对 destDir 的 '\' 路径。cb(frac 0..1)
    static bool unpackDist(const std::wstring& nodeZipPath, const std::wstring& destDir,
                           const std::function<void(double)>& cb,
                           std::vector<std::string>* fileList);

    // 计算 fileList 所列文件的清单哈希（路径+大小+内容摘要的聚合）
    static std::string fileListHash(const std::wstring& baseDir, const std::vector<std::string>& fileList);

    static std::wstring exeInDir(const std::wstring& dir);
};

} // namespace kg
