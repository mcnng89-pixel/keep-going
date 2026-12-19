// uninstaller_engine.h — 卸载引擎（独立于主程序与 Node.js）
#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include "../common/config.h"
#include "install_record.h"
#include "engine_status.h"

namespace kg {

struct UninstallContext {
    UninstallerConfig uc;
    VersionConfig vc;
    std::wstring installDir;          // 已定位的安装目录
    bool removeNode = false;          // 用户勾选「同时卸载 Node.js」
    bool allowUserDataDelete = false; // 用户对删除用户数据二次确认的结果
};

class UninstallerEngine {
public:
    UninstallerEngine() = default;
    ~UninstallerEngine();
    void start(const UninstallContext& ctx);
    bool running() const;
    void join();
    EngineStatus status() const { return st_; }

private:
    static DWORD WINAPI threadProc(LPVOID p);
    void run(UninstallContext ctx);
    void setStatus(LONG state, LONG percent, const std::wstring& text, const std::wstring& detail = L"");

    HANDLE thread_ = nullptr;
    EngineStatus st_;
    UninstallContext ctx_;
};

} // namespace kg
