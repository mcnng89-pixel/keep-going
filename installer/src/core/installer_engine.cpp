// installer_engine.cpp — 安装流程编排（真实进度：按解压字节推进，绝不使用定时器伪造）
#include "installer_engine.h"
#include "../common/sha256.h"
#include "payload.h"
#include "node_env.h"
#include <shlobj.h>
#include <shobjidl.h>

namespace kg {

DWORD WINAPI InstallerEngine::threadProc(LPVOID p) {
    auto* eng = (InstallerEngine*)p;
    eng->run(eng->ctx_);
    return 0;
}

InstallerEngine::~InstallerEngine() { join(); }

void InstallerEngine::start(const InstallContext& ctx) {
    if (thread_) return;
    ctx_ = ctx;
    cancel_ = 0;
    thread_ = CreateThread(nullptr, 0, threadProc, this, 0, nullptr);
}

void InstallerEngine::requestCancel() { InterlockedExchange(&cancel_, 1); }

bool InstallerEngine::running() const {
    return thread_ && WaitForSingleObject(thread_, 0) == WAIT_TIMEOUT;
}

void InstallerEngine::join() {
    if (thread_) { WaitForSingleObject(thread_, INFINITE); CloseHandle(thread_); thread_ = nullptr; }
}

void InstallerEngine::setStatus(LONG state, LONG percent, const std::wstring& text, const std::wstring& detail) {
    InterlockedExchange(&st_.state, state);
    InterlockedExchange(&st_.percent, percent);
    wcsncpy(st_.text, text.c_str(), 190); st_.text[191] = 0;
    wcsncpy(st_.detail, detail.c_str(), 2046); st_.detail[2047] = 0;
}

// ---------- 小工具：快捷方式 ----------
static bool createShortcut(const std::wstring& lnkPath, const std::wstring& target,
                           const std::wstring& args, const std::wstring& cwd) {
    IShellLinkW* link = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                IID_IShellLinkW, (void**)&link)))
        return false;
    link->SetPath(target.c_str());
    if (!args.empty()) link->SetArguments(args.c_str());
    if (!cwd.empty()) link->SetWorkingDirectory(cwd.c_str());
    IPersistFile* pf = nullptr;
    bool ok = SUCCEEDED(link->QueryInterface(IID_IPersistFile, (void**)&pf));
    if (ok) ok = SUCCEEDED(pf->Save(lnkPath.c_str(), TRUE));
    if (pf) pf->Release();
    link->Release();
    return ok;
}

static std::wstring knownFolder(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr;
    std::wstring r;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p)) && p) { r = p; CoTaskMemFree(p); }
    return r;
}

// ---------- 主流程 ----------
void InstallerEngine::run(InstallContext ctx) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    auto& ic = ctx.ic;
    auto& vc = ctx.vc;
    auto& rc = ctx.rc;

    logLine(L"=== KeepGoing 安装器启动 ===");
    logLine(L"appVersion=" + utf8ToWide(vc.appVersion) + L" installerVersion=" + utf8ToWide(vc.installerVersion) +
            L" profile=" + utf8ToWide(vc.buildProfile));

    setStatus(1, 0, utf8ToWide(ic.texts.phaseInit));

    // ---- 构建档案检查：测试构建禁止安装（不能假装安装成功）----
    if (vc.buildProfile == "test") {
        logLine(L"测试构建，拒绝安装");
        setStatus(3, 0, utf8ToWide(ic.texts.failTitle),
                  utf8ToWide(ic.texts.testBanner) +
                  L"\r\n请在 Payload 目录填入资源后使用 --profile release 或 --profile demo 重新构建。");
        CoUninitialize();
        return;
    }

    // ---- 安装目录校验 ----
    std::wstring dir = normalizePath(ctx.installDir);
    if (dir.size() < 3 || dir[1] != L':') {
        setStatus(3, 0, utf8ToWide(ic.texts.failTitle),
                  L"安装目录无效：" + dir + L"。请填写绝对路径（如 D:\\KeepGoing）。");
        CoUninitialize();
        return;
    }
    if (dir.size() == 3 && dir[2] == L'\\') {
        setStatus(3, 0, utf8ToWide(ic.texts.failTitle), L"不能安装到磁盘根目录：" + dir);
        CoUninitialize();
        return;
    }
    if (!createDirs(dir)) {
        setStatus(3, 0, utf8ToWide(ic.texts.failTitle),
                  L"无法创建安装目录：" + dir + L"（" + errMsg(GetLastError()) + L"）");
        CoUninitialize();
        return;
    }
    {
        std::wstring t = combine(dir, L".kg-write-test");
        if (!writeFile(t, "1", 1)) {
            setStatus(3, 0, utf8ToWide(ic.texts.failTitle),
                      L"安装目录不可写：" + dir + L"。请更换目录或以管理员身份运行。");
            CoUninitialize();
            return;
        }
        deleteFileQuiet(t);
    }

    // ---- 升级检测 ----
    InstallRecord old;
    bool upgrading = old.loadFrom(dir, ic.recordDirName);
    if (upgrading && ic.upgradeMode == "ask") {
        std::wstring msg = replaceAll(utf8ToWide(ic.texts.upgradeBanner), L"%s", utf8ToWide(old.appVersion));
        if (MessageBoxW(GetForegroundWindow(), msg.c_str(), utf8ToWide(ic.appName).c_str(),
                        MB_YESNO | MB_ICONQUESTION) != IDYES) {
            setStatus(4, 0, L"已取消", L"");
            CoUninitialize();
            return;
        }
    }

    // ---- 打开内嵌载荷 ----
    Payload payload;
    if (!payload.open()) {
        logLine(utf8ToWide(payload.lastError()));
        setStatus(3, 0, utf8ToWide(ic.texts.failTitle), L"读取内嵌资源失败：" + utf8ToWide(payload.lastError()));
        CoUninitialize();
        return;
    }
    std::wstring tempRes = tempDir(L"KeepGoing_Setup_tmp");

    std::vector<std::pair<std::string, unsigned long long>> installedFiles; // 相对安装目录

    // 回滚：删除本次已写入的文件（不含被 skipFn 保留的旧文件），恢复状态并退出
    auto rollback = [&](LONG st, const std::wstring& title, const std::wstring& detail) {
        logLine(L"回滚已写入文件（状态 " + std::to_wstring(st) + L"）");
        for (auto it = installedFiles.rbegin(); it != installedFiles.rend(); ++it)
            deleteFileQuiet(combine(dir, utf8ToWide(it->first)));
        std::wstring nodeDir = combine(dir, replaceAll(utf8ToWide(rc.installRelativeDir), L"/", L"\\"));
        if (dirExists(nodeDir)) removeDirRecursive(nodeDir);
        removeDirRecursive(combine(dir, utf8ToWide(ic.recordDirName)));
        removeDirRecursive(tempRes);
        setStatus(st, 0, title, detail);
        CoUninitialize();
    };

    // ---- Node.js 决策（按当前系统版本选择规则与内置包）----
    setStatus(1, 20, utf8ToWide(ic.texts.phaseDetectNode));
    std::string osId = windowsVersionId();
    const NodeOsRule& rule = NodeEnv::selectRule(rc, osId);
    logLine(L"系统版本: " + utf8ToWide(osId) + L" → Node 规则 min=" + utf8ToWide(rule.minVersion) +
            L" max=" + utf8ToWide(rule.maxVersion) + L" zip=" + utf8ToWide(rule.zip));
    std::string strategy = rc.strategy;
    NodeInfo node;
    std::wstring nodePlan = L"skip";   // bundled | system | skip
    std::wstring nodeNotice;

    auto needBundled = [&]() { return !rule.zip.empty() && payload.findEntry(rule.zip) >= 0; };

    if (strategy == "auto" || strategy == "system" || strategy == "bundled") {
        bool sysFound = (strategy != "bundled") && NodeEnv::detectSystem(rc, node);
        bool versionOk = sysFound && NodeEnv::versionInRule(node.version, rule);

        if (strategy == "bundled") {
            nodePlan = needBundled() ? L"bundled" : L"";
        } else if (!sysFound) {
            if (strategy == "system") {
                nodeNotice = L"未检测到 Node.js 环境，且策略为 system，无法继续。";
                nodePlan = L"";
            } else {
                nodePlan = needBundled() ? L"bundled" : L"";
            }
        } else if (versionOk) {
            nodePlan = L"system";
        } else {
            // 现有 Node 不在该系统允许的版本区间内
            std::wstring rangeDesc = L"v" + utf8ToWide(rule.minVersion) +
                                     (rule.maxVersion.empty() ? L" 及以上"
                                                              : L" 至 v" + utf8ToWide(rule.maxVersion) + L"（不含）");
            std::string act = rc.onSystemVersionMismatch;
            if (act == "useSystem") {
                nodePlan = L"system";
            } else if (act == "fail") {
                nodePlan = L"";
                nodeNotice = L"检测到 Node.js v" + utf8ToWide(node.version) + L"，但当前系统（" +
                             utf8ToWide(osId) + L"）只支持 " + rangeDesc + L"。";
            } else if (act == "ask") {
                std::wstring q = L"检测到 Node.js v" + utf8ToWide(node.version) + L"，但当前系统（" +
                                 utf8ToWide(osId) + L"）只支持 " + rangeDesc + L"。\r\n\r\n" +
                                 L"是 = 安装 Keep Going 专用内置 Node.js（推荐，不影响现有环境）\r\n" +
                                 L"否 = 继续使用现有版本\r\n取消 = 中止安装";
                int r = MessageBoxW(GetForegroundWindow(), q.c_str(), utf8ToWide(ic.appName).c_str(),
                                    MB_YESNOCANCEL | MB_ICONQUESTION);
                if (r == IDYES) nodePlan = needBundled() ? L"bundled" : L"";
                else if (r == IDNO) nodePlan = L"system";
                else { setStatus(4, 0, L"已取消", L""); CoUninitialize(); return; }
            } else { // useBundled：默认安全策略，装本系统对应的私有运行环境
                nodePlan = needBundled() ? L"bundled" : L"";
            }
        }
        if (nodePlan == L"bundled" && !needBundled()) {
            setStatus(3, 0, utf8ToWide(ic.texts.failTitle),
                      L"当前系统（" + utf8ToWide(osId) + L"）需要内置 Node.js，但载荷中缺少 " +
                      utf8ToWide(rule.zip) +
                      L"。请在 Payload/NodeJS 放入对应系统的官方 Windows 版 node 包后重新构建。");
            CoUninitialize();
            return;
        }
        if (nodePlan.empty()) {
            setStatus(3, 0, utf8ToWide(ic.texts.failTitle),
                      nodeNotice.empty() ? L"Node.js 环境处理失败。" : nodeNotice);
            CoUninitialize();
            return;
        }
    }

    // ---- 解压载荷（真实字节进度 10% → 80%）----
    // Resources/* 只进入临时目录；其余进入安装目录。一次遍历，进度单调递增。
    setStatus(1, 100, utf8ToWide(ic.texts.phaseExtract));
    {
        std::vector<std::string> allExtracted;
        auto router = [&](const std::string& name) -> std::wstring {
            if (name.compare(0, 10, "Resources/") == 0)
                return combine(tempRes, replaceAll(utf8ToWide(name), L"/", L"\\"));
            return combine(dir, replaceAll(utf8ToWide(name), L"/", L"\\"));
        };
        auto cb = [&](const std::string&, unsigned long long done, unsigned long long total) {
            long p = 100 + (long)((double)done / (total ? (double)total : 1.0) * 700.0);
            setStatus(1, p, utf8ToWide(ic.texts.phaseExtract));
        };
        auto cancelFn = [&]() { return cancel_ != 0; };
        // 升级时保留用户配置文件：命中 preserveOnUpgrade 前缀且文件已存在 → 跳过覆写
        auto skipFn = [&](const std::string& name) {
            if (!upgrading || ic.preserveOnUpgrade.empty()) return false;
            std::string nm = name;
            for (auto& c : nm) if (c == '/') c = '\\';
            for (auto& p : ic.preserveOnUpgrade) {
                std::string pp = p;
                for (auto& c : pp) if (c == '/') c = '\\';
                if (nm.compare(0, pp.size(), pp) == 0 && fileExists(combine(dir, utf8ToWide(nm))))
                    return true;
            }
            return false;
        };
        int extractedCount = payload.extractAll("", L"", cb, &allExtracted, router, cancelFn, skipFn);
        if (cancel_) return rollback(4, L"已取消", L"安装已取消，已写入的文件已清理。");
        if (extractedCount != (int)allExtracted.size()) {
            return rollback(3, utf8ToWide(ic.texts.failTitle),
                            L"解压安装文件失败：" + utf8ToWide(payload.lastError()) +
                            L"。请检查磁盘空间与权限后重试。");
        }
        if (allExtracted.empty()) {
            setStatus(3, 0, utf8ToWide(ic.texts.failTitle), L"载荷中没有任何安装文件。");
            CoUninitialize();
            return;
        }
        for (auto& f : allExtracted) {
            if (f.compare(0, 10, "Resources/") == 0) continue;
            std::wstring full = combine(dir, replaceAll(utf8ToWide(f), L"/", L"\\"));
            std::string rel = f;
            for (auto& ch : rel) if (ch == '/') ch = '\\';
            installedFiles.push_back({rel, fileSizeOf(full)});
        }
        if (installedFiles.empty()) {
            setStatus(3, 0, utf8ToWide(ic.texts.failTitle),
                      L"载荷中只有界面资源，没有主程序文件。请在 Payload/KeepGoing 放入主程序。");
            CoUninitialize();
            return;
        }
    }

    // ---- Node.js 安装（80% → 90%，按当前系统规则选择内置包）----
    setStatus(1, 800, utf8ToWide(ic.texts.phaseNode));
    NodeRecord nr;
    nr.osId = osId;
    if (nodePlan == L"bundled") {
        std::wstring zipPath = combine(dir, replaceAll(utf8ToWide(rule.zip), L"/", L"\\"));
        std::wstring nodeDir = combine(dir, replaceAll(utf8ToWide(rc.installRelativeDir), L"/", L"\\"));
        std::vector<std::string> fileList;
        bool ok = NodeEnv::unpackDist(zipPath, nodeDir,
            [&](double f) { if (!cancel_) setStatus(1, 800 + (long)(f * 100.0), utf8ToWide(ic.texts.phaseNode)); },
            &fileList);
        if (!ok || cancel_) {
            if (cancel_) return rollback(4, L"已取消", L"安装已取消，已写入的文件已清理。");
            return rollback(3, utf8ToWide(ic.texts.failTitle), L"内置 Node.js 解压失败：" + zipPath);
        }
        std::string ver;
        if (!NodeEnv::verify(NodeEnv::exeInDir(nodeDir), ver)) {
            return rollback(3, utf8ToWide(ic.texts.failTitle),
                            L"内置 Node.js 校验失败（node --version 未通过）。请确认 " + utf8ToWide(rule.zip) +
                            L" 中是对应系统的官方 Windows 版发行包。");
        }
        nr.source = "bundled";
        nr.path = nodeDir;
        nr.exe = NodeEnv::exeInDir(nodeDir);
        nr.version = ver;
        nr.fileList = fileList;
        nr.fileListHash = NodeEnv::fileListHash(nodeDir, fileList);
        node = NodeInfo{true, nr.exe, ver, "bundled"};
        // 从安装清单移除 node 包条目并清理 NodeJS 目录
        std::wstring zipRel = replaceAll(utf8ToWide(rule.zip), L"/", L"\\");
        for (auto it = installedFiles.begin(); it != installedFiles.end();) {
            if (startsWith(lower(utf8ToWide(it->first)), lower(zipRel))) it = installedFiles.erase(it);
            else ++it;
        }
        deleteFileQuiet(zipPath);
        std::wstring nodeJsDir = parentDir(zipPath);
        if (!nodeJsDir.empty() && nodeJsDir != dir) removeDirRecursive(nodeJsDir);
        nodeNotice = L"已按当前系统（" + utf8ToWide(osId) + L"）安装 Keep Going 专用 Node.js v" +
                     utf8ToWide(ver) + L"（独立目录，不影响系统中其他 Node.js）。";
    } else if (nodePlan == L"system") {
        nr.source = "system";
        nr.exe = node.exePath;
        nr.version = node.version;
        nodeNotice = L"复用系统 Node.js v" + utf8ToWide(node.version) + L"（符合当前系统要求）。";
    } else {
        nr.source = "skip";
        nodeNotice = L"按配置跳过 Node.js 安装。";
    }

    // ---- 写安装记录 + 注册表 + 快捷方式（90% → 94%）----
    setStatus(1, 900, utf8ToWide(ic.texts.phaseRecord));
    {
        InstallRecord rec;
        rec.appName = ic.appName;
        rec.appVersion = vc.appVersion;
        rec.installerVersion = vc.installerVersion;
        rec.buildProfile = vc.buildProfile;
        rec.installDir = dir;
        rec.installedAt = fmtTime();
        rec.markerToken = nr.source == "bundled" ? randomToken(32) : "";
        if (nr.source == "bundled") {
            // 归属标记：记录中的 token 必须与 node 目录内标记文件一致，卸载器才允许删除
            writeFile(combine(nr.path, L".keepgoing-node-marker"), rec.markerToken.data(), rec.markerToken.size());
        }
        rec.node = nr;
        rec.files = installedFiles;

        std::wstring uninstExe = combine(combine(dir, utf8ToWide(ic.recordDirName)),
                                         utf8ToWide(ic.embeddedUninstallerName));
        if (ic.createDesktopShortcut) {
            std::wstring desktop = knownFolder(FOLDERID_Desktop);
            if (!desktop.empty()) {
                std::wstring target = resolvePath(dir, ic.launchExe);
                std::wstring cwd = resolvePath(dir, ic.launchCwd);
                std::wstring lnk = combine(desktop, utf8ToWide(ic.appName) + L".lnk");
                if (createShortcut(lnk, target, utf8ToWide(ic.launchArgs), cwd))
                    rec.shortcuts.push_back(lnk);
            }
        }
        if (ic.createStartMenuShortcut) {
            std::wstring programs = knownFolder(FOLDERID_Programs);
            if (!programs.empty()) {
                std::wstring folder = combine(programs, utf8ToWide(ic.appName));
                createDirs(folder);
                std::wstring target = resolvePath(dir, ic.launchExe);
                std::wstring cwd = resolvePath(dir, ic.launchCwd);
                std::wstring lnk = combine(folder, utf8ToWide(ic.appName) + L".lnk");
                if (createShortcut(lnk, target, utf8ToWide(ic.launchArgs), cwd))
                    rec.shortcuts.push_back(lnk);
            }
        }

        // 注册表（按配置 HKCU/HKLM）
        std::wstring rest;
        HKEY root = parseRoot(utf8ToWide(ic.registryRoot), rest);
        regWriteString(root, rest, L"InstallDir", dir);
        regWriteString(root, rest, L"Version", utf8ToWide(vc.appVersion));
        regWriteString(root, rest, L"UninstallString", uninstExe);
        rec.registryKeys.push_back(ic.registryRoot);
        std::wstring unkey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\" + utf8ToWide(ic.appName);
        regWriteString(HKEY_CURRENT_USER, unkey, L"DisplayName", utf8ToWide(ic.appName));
        regWriteString(HKEY_CURRENT_USER, unkey, L"DisplayVersion", utf8ToWide(vc.appVersion));
        regWriteString(HKEY_CURRENT_USER, unkey, L"InstallLocation", dir);
        regWriteString(HKEY_CURRENT_USER, unkey, L"UninstallString", uninstExe);
        rec.registryKeys.push_back("HKCU\\" + wideToUtf8(unkey));

        rec.saveTo(dir, ic.recordDirName);
    }

    // ---- 校验（94% → 100%）。全部通过前绝不显示 100%。----
    setStatus(1, 940, utf8ToWide(ic.texts.phaseVerify));
    if (ic.verifyAfterExtract) {
        for (auto& f : installedFiles) {
            std::wstring full = combine(dir, utf8ToWide(f.first));
            if (!fileExists(full))
                return rollback(3, utf8ToWide(ic.texts.failTitle), L"校验失败，缺少文件：" + full);
        }
        if (nr.source == "bundled" && !fileExists(nr.exe))
            return rollback(3, utf8ToWide(ic.texts.failTitle), L"校验失败，缺少 node.exe。");
    }

    removeDirRecursive(tempRes);

    {
        std::wstring summary = L"安装目录：" + dir + L"\r\n版本：" + utf8ToWide(vc.appVersion);
        if (!nodeNotice.empty()) summary += L"\r\n" + nodeNotice;
        if (upgrading) summary += L"\r\n已从 " + utf8ToWide(old.appVersion) + L" 覆盖升级。";
        logLine(L"安装成功 " + dir);
        setStatus(2, 1000, utf8ToWide(ic.texts.doneTitle), summary);
    }
    CoUninitialize();
}

} // namespace kg
