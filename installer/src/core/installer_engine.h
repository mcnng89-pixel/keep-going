// installer_engine.h — 安装引擎（配置驱动，与 UI 解耦）
#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include "../common/config.h"
#include "install_record.h"
#include "engine_status.h"

namespace kg {

struct InstallContext {
    InstallerConfig ic;
    VersionConfig vc;
    RuntimeConfig rc;
    std::wstring installDir;        // 已展开环境变量的绝对路径
    bool openAfterInstall = false;  // 完成界面勾选后传入（引擎当前仅用于记录）
};

class InstallerEngine {
public:
    InstallerEngine() = default;
    ~InstallerEngine();
    void start(const InstallContext& ctx);   // 起工作线程
    void requestCancel();
    bool running() const;
    void join();
    EngineStatus status() const { return st_; }

private:
    static DWORD WINAPI threadProc(LPVOID p);
    void run(InstallContext ctx);
    void setStatus(LONG state, LONG percent, const std::wstring& text, const std::wstring& detail = L"");

    HANDLE thread_ = nullptr;
    EngineStatus st_;
    InstallContext ctx_;
    volatile LONG cancel_ = 0;
};

} // namespace kg
