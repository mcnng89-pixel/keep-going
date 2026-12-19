// uninstaller_engine.cpp — 卸载流程：只删安装记录内的文件，未知文件一律保留
#include "uninstaller_engine.h"
#include "node_env.h"
#include "../common/sha256.h"
#include "../common/util.h"

namespace kg {

DWORD WINAPI UninstallerEngine::threadProc(LPVOID p) {
    auto* eng = (UninstallerEngine*)p;
    eng->run(eng->ctx_);
    return 0;
}

UninstallerEngine::~UninstallerEngine() { join(); }

void UninstallerEngine::start(const UninstallContext& ctx) {
    if (thread_) return;
    ctx_ = ctx;
    thread_ = CreateThread(nullptr, 0, threadProc, this, 0, nullptr);
}

bool UninstallerEngine::running() const {
    return thread_ && WaitForSingleObject(thread_, 0) == WAIT_TIMEOUT;
}

void UninstallerEngine::join() {
    if (thread_) { WaitForSingleObject(thread_, INFINITE); CloseHandle(thread_); thread_ = nullptr; }
}

void UninstallerEngine::setStatus(LONG state, LONG percent, const std::wstring& text, const std::wstring& detail) {
    InterlockedExchange(&st_.state, state);
    InterlockedExchange(&st_.percent, percent);
    wcsncpy(st_.text, text.c_str(), 190); st_.text[191] = 0;
    wcsncpy(st_.detail, detail.c_str(), 2046); st_.detail[2047] = 0;
}

// 收集目录下全部文件（递归），返回相对 base 的 '\' 路径
static void collectFiles(const std::wstring& dir, const std::wstring& base, std::vector<std::wstring>& out) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        std::wstring name = fd.cFileName;
        if (name == L"." || name == L"..") continue;
        std::wstring full = dir + L"\\" + name;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) collectFiles(full, base, out);
        else {
            std::wstring rel = full.size() > base.size() ? full.substr(base.size() + 1) : L"";
            out.push_back(rel);
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

// 删除空目录（自底向上），跳过 preserve 路径；若 installDir 本身为空则一并删除
static void removeEmptyDirs(const std::wstring& dir, const std::wstring& root,
                            const std::vector<std::string>& preserve) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        std::wstring name = fd.cFileName;
        if (name == L"." || name == L"..") continue;
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        std::wstring full = dir + L"\\" + name;
        std::wstring rel = full.size() > root.size() ? full.substr(root.size() + 1) : L"";
        bool skip = false;
        for (auto& p : preserve) {
            std::wstring wp = replaceAll(utf8ToWide(p), L"/", L"\\");
            if (rel == wp || startsWith(rel, wp + L"\\")) { skip = true; break; }
        }
        if (skip) continue;
        removeEmptyDirs(full, root, preserve);
        RemoveDirectoryW(full.c_str()); // 仅当为空时成功
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    if (dir != root) RemoveDirectoryW(dir.c_str());
}

static bool matchesPreserve(const std::wstring& rel, const std::vector<std::string>& preserve) {
    for (auto& p : preserve) {
        std::wstring wp = lower(replaceAll(utf8ToWide(p), L"/", L"\\"));
        while (wp.size() > 1 && wp.back() == L'\\') wp.pop_back();
        std::wstring r = lower(rel);
        if (r == wp || startsWith(r, wp + L"\\")) return true;
    }
    return false;
}

void UninstallerEngine::run(UninstallContext ctx) {
    auto& uc = ctx.uc;
    auto& vc = ctx.vc;

    logLine(L"=== KeepGoing 卸载器启动 ===");
    std::wstring dir = normalizePath(ctx.installDir);
    if (!dirExists(dir)) {
        setStatus(3, 0, utf8ToWide(uc.texts.failTitle), L"未找到安装目录：" + dir);
        return;
    }

    // ---- 读取安装记录（无法确认归属则拒绝删除）----
    InstallRecord rec;
    if (!rec.loadFrom(dir, uc.recordDirName)) {
        logLine(L"未找到安装记录，拒绝删除 " + dir);
        setStatus(3, 0, utf8ToWide(uc.texts.failTitle),
                  L"未找到安装记录（.keepgoing\\install-record.json），无法确认该目录由 Keep Going 安装器创建。\r\n"
                  L"为保护用户数据，本次不会删除任何文件。");
        return;
    }
    logLine(L"安装记录读取成功，版本 " + utf8ToWide(rec.appVersion) + L"，文件数 " + std::to_wstring(rec.files.size()));

    // ---- 组装删除计划 ----
    std::vector<std::wstring> plan;      // 绝对路径
    std::vector<std::wstring> planRel;   // 相对安装目录（展示用）

    auto addFile = [&](const std::wstring& relW) {
        std::wstring full = combine(dir, relW);
        if (!pathWithin(dir, full)) return false;
        plan.push_back(full);
        planRel.push_back(relW);
        return true;
    };

    if (uc.onlyInstalledFiles) {
        for (auto& f : rec.files) {
            std::wstring rel = utf8ToWide(f.first);
            if (matchesPreserve(rel, uc.preservePaths)) continue;
            addFile(rel);
        }
    }
    // 配置的额外删除路径（默认空）
    for (auto& p : uc.extraDeletePaths) {
        std::wstring rel = replaceAll(utf8ToWide(p), L"/", L"\\");
        if (matchesPreserve(rel, uc.preservePaths)) continue;
        std::wstring full = combine(dir, rel);
        if (!pathWithin(dir, full)) continue;
        if (fileExists(full)) { plan.push_back(full); planRel.push_back(rel); }
        else if (dirExists(full)) {
            std::vector<std::wstring> files;
            collectFiles(full, dir, files);
            for (auto& f : files) if (!matchesPreserve(f, uc.preservePaths)) { plan.push_back(combine(dir, f)); planRel.push_back(f); }
        }
    }

    // ---- Node.js 归属校验（只有能确认归属的内置环境才会被删除）----
    bool nodeRemoved = false;
    std::wstring nodeNotice;
    if (ctx.removeNode && uc.nodeUninstallEnabled) {
        if (rec.node.source == "bundled" && uc.nodeUninstallStrategy == "bundledOnly") {
            bool okToDelete = true;
            if (uc.nodeRequireMarker) {
                std::vector<unsigned char> mbuf;
                std::wstring markerPath = combine(rec.node.path, L".keepgoing-node-marker");
                okToDelete = readFile(markerPath, mbuf) &&
                             std::string((const char*)mbuf.data(), mbuf.size()) == rec.markerToken;
                if (!okToDelete) nodeNotice = L"Node.js 归属标记缺失或不符，已保留。";
            }
            if (okToDelete && uc.nodeVerifyFileListHash && !rec.node.fileListHash.empty()) {
                std::string h = NodeEnv::fileListHash(rec.node.path, rec.node.fileList);
                if (h != rec.node.fileListHash) {
                    okToDelete = false;
                    nodeNotice = L"Node.js 目录内容与安装记录不符（可能被其他程序修改），已保留。";
                }
            }
            if (okToDelete) {
                for (auto& f : rec.node.fileList) {
                    std::wstring full = combine(rec.node.path, utf8ToWide(f));
                    if (pathWithin(rec.node.path, full)) plan.push_back(full);
                }
                nodeRemoved = true;
            }
        } else if (rec.node.source == "system") {
            nodeNotice = L"当前使用的是系统共享 Node.js，不属于 Keep Going，已保留。";
        } else {
            nodeNotice = L"未找到可确认归属的 Node.js 环境，已保留。";
        }
    }

    // ---- 用户数据（默认保留；删除需配置开启 + 二次确认）----
    if (uc.userDataDeleteOnUninstall && ctx.allowUserDataDelete) {
        for (auto& p : uc.preservePaths) {
            std::wstring rel = replaceAll(utf8ToWide(p), L"/", L"\\");
            std::wstring full = combine(dir, rel);
            if (dirExists(full) && pathWithin(dir, full)) {
                std::vector<std::wstring> files;
                collectFiles(full, dir, files);
                for (auto& f : files) { plan.push_back(combine(dir, f)); }
            }
        }
    }

    // ---- 执行删除（真实进度：按已删除文件计数）----
    size_t total = plan.size();
    size_t done = 0, failed = 0;
    setStatus(1, 0, utf8ToWide(uc.texts.uninstallingTitle));
    for (auto& f : plan) {
        bool ok = !fileExists(f) || deleteFileQuiet(f);
        if (!ok) ++failed;
        ++done;
        long p = total ? (long)((double)done / (double)total * 1000.0) : 1000;
        setStatus(1, p, utf8ToWide(uc.texts.uninstallingTitle));
    }

    // ---- 快捷方式与注册表 ----
    if (uc.shortcutCleanup) {
        for (auto& s : rec.shortcuts) deleteFileQuiet(s);
    }
    if (uc.registryCleanup) {
        for (auto& k : rec.registryKeys) {
            std::wstring rest;
            HKEY root = parseRoot(utf8ToWide(k), rest);
            regDeleteKey(root, rest);
        }
        regDeleteKey(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\" + utf8ToWide(uc.appName));
    }

    // ---- 删除记录目录与空目录 ----
    removeDirRecursive(InstallRecord::recordDirOf(dir, uc.recordDirName));
    if (uc.removeEmptyDirs) removeEmptyDirs(dir, dir, uc.preservePaths);
    if (nodeRemoved) {
        removeEmptyDirs(rec.node.path, rec.node.path, {});
        if (dirExists(rec.node.path)) removeDirRecursive(rec.node.path); // 若仍有残留（未知文件）一并移除属于我们的目录
    }

    // ---- 汇总 ----
    std::wstring detail;
    if (failed > 0) detail += L"有 " + std::to_wstring(failed) + L" 个文件未能删除（可能被占用）。\r\n";
    if (!nodeNotice.empty()) detail += nodeNotice + L"\r\n";
    // 剩余未知文件
    if (dirExists(dir)) {
        std::vector<std::wstring> left;
        collectFiles(dir, dir, left);
        if (!left.empty()) {
            detail += L"以下文件/目录不属于安装记录，已保留：\r\n";
            size_t show = left.size() > 8 ? 8 : left.size();
            for (size_t i = 0; i < show; ++i) detail += L"  " + left[i] + L"\r\n";
            if (left.size() > show) detail += L"  … 等共 " + std::to_wstring(left.size()) + L" 项\r\n";
        }
    } else {
        detail += L"安装目录已完全移除。\r\n";
    }
    logLine(L"卸载完成，删除文件 " + std::to_wstring(done) + L" 个，失败 " + std::to_wstring(failed) + L" 个");
    if (failed > 0) setStatus(3, 1000, utf8ToWide(uc.texts.failTitle), detail);
    else setStatus(2, 1000, utf8ToWide(uc.texts.doneTitle), detail);
}

} // namespace kg
