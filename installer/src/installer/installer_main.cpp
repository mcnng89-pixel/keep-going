// installer_main.cpp — Keep Going 安装器主界面
// 状态机：Idle → Installing → Done / Failed（取消回 Idle）
// 界面只负责展示与交互；安装逻辑全部在 InstallerEngine 中。
#include <windows.h>
#include <wtypes.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <vfw.h>
#include <vector>
#include "../common/util.h"
#include "../common/resource.h"
#include "../common/config.h"
#include "../ui/dark_ui.h"
#include "../video/video_player.h"
#include "../core/payload.h"
#include "../core/installer_engine.h"
#include "../core/install_record.h"

using namespace kg;

enum UiState { S_IDLE, S_INSTALLING, S_DONE, S_FAILED };

struct App {
    HINSTANCE hinst = nullptr;
    HWND hwnd = nullptr;
    InstallerConfig ic;
    VersionConfig vc;
    RuntimeConfig rc;
    UiTheme theme;
    Gdiplus::Image* logo = nullptr;

    VideoPlayer player;
    InstallerEngine engine;

    UiState st = S_IDLE;
    bool moreOptions = false;
    bool openChecked = false;
    bool videoFailed = false;
    std::wstring banner;               // 测试/演示构建提示
    std::wstring doneDetail, failDetail;
    std::wstring currentInstallDir;    // 本次实际使用的安装目录
    int hoverBtn = 0;                  // 1=安装 2=浏览 3=完成 4=更多选项

    DarkEdit editDir;
    RECT rcInstallBtn, rcBrowseBtn, rcFinishBtn, rcCloseBtn, rcMoreBtn;
    DarkCheckbox chkOpen;

    RECT videoRect = {0,0,0,0};
    RECT logoCur = {0,0,0,0}, logoFrom = {0,0,0,0}, logoTo = {0,0,0,0};
    unsigned long long animStart = 0;

    std::wstring installDirText() const { return editDir.text(); }
};

static App* g_app = nullptr;

// ---------------- 布局 ----------------
static int panelH() { return g_app->moreOptions ? 150 : 0; }

static void layout(App& a) {
    RECT rc;
    GetClientRect(a.hwnd, &rc);
    int W = rc.right, H = rc.bottom;
    int ph = panelH();
    int cy = H - ph;

    // 视频区域：宽高为 0 → 自动（16:9 占满可用宽度）；指定宽高按比例适配窗口；
    // x/y 为 0 → 居中。顶部留标题栏、底部留状态与进度条空间。
    {
        int topReserve = 96, bottomReserve = 118;
        int availW = W - 80, availH = H - topReserve - bottomReserve;
        int vw, vh;
        if (a.ic.video.width > 0 && a.ic.video.height > 0) {
            vw = a.ic.video.width;
            vh = a.ic.video.height;
            double s = (double)availW / vw < (double)availH / vh ? (double)availW / vw : (double)availH / vh;
            if (s < 1.0) { vw = (int)(vw * s); vh = (int)(vh * s); }
            if (vw < 16 || vh < 16) { vw = 16; vh = 16; }
        } else {
            vw = availW;
            vh = (int)(vw * 9.0 / 16.0);
        }
        int vx = a.ic.video.x != 0 ? a.ic.video.x : (W - vw) / 2;
        int vy = a.ic.video.y != 0 ? a.ic.video.y : topReserve + (availH - vh) / 2;
        a.videoRect = {vx, vy, vx + vw, vy + vh};
    }

    a.rcCloseBtn = {W - 42, 8, W - 14, 34};
    a.rcInstallBtn = {W / 2 - 110, cy - 96, W / 2 + 110, cy - 44};
    a.rcFinishBtn = {W / 2 - 110, cy - 92, W / 2 + 110, cy - 40};
    a.rcBrowseBtn = {W - 150, H - ph + 44, W - 40, H - ph + 72};
    a.rcMoreBtn = {W / 2 - 90, cy - 36, W / 2 + 90, cy - 8};
    a.chkOpen.rc = {W / 2 - 130, cy - 116, W / 2 + 130, cy - 92};

    // Logo 动画目标
    RECT big = {W / 2 - a.ic.logo.idleW / 2, a.ic.logo.idleY,
                W / 2 + a.ic.logo.idleW / 2, a.ic.logo.idleY + a.ic.logo.idleH};
    RECT small = {16, a.ic.logo.activeY, 16 + a.ic.logo.activeW, a.ic.logo.activeY + a.ic.logo.activeH};
    RECT* target = nullptr;
    if (a.st == S_IDLE || a.st == S_DONE) target = &big;
    else if (a.st == S_INSTALLING) target = &small;

    if (a.logoCur.left == 0 && a.logoCur.right == 0) {
        a.logoCur = big;
        a.logoFrom = a.logoTo = big;
    } else if (target && (a.logoTo.left != target->left || a.logoTo.top != target->top)) {
        a.logoFrom = a.logoCur;
        a.logoTo = *target;
        a.animStart = nowMs();
    }
}

// ---------------- 绘制 ----------------
static void drawIdle(Canvas& c, App& a) {
    int W = c.W(), H = c.H();
    int ph = panelH();
    int cy = H - ph;

    if (a.logo) c.drawImage(a.logo, a.logoCur);
    else c.drawText(utf8ToWide(a.ic.appName), a.logoCur, a.theme.fontBig, a.theme.accent);

    RECT name = {a.logoCur.left - 200, a.logoCur.bottom + 4, a.logoCur.right + 200, a.logoCur.bottom + 40};
    c.drawText(utf8ToWide(a.ic.appName), name, a.theme.fontBig, a.theme.text);
    RECT vrc = {a.logoCur.left - 200, a.logoCur.bottom + 40, a.logoCur.right + 200, a.logoCur.bottom + 64};
    c.drawText(L"v" + utf8ToWide(a.vc.appVersion), vrc, a.theme.fontSmall, a.theme.dim);

    if (!a.banner.empty()) {
        RECT b = {60, a.logoCur.bottom + 64, W - 60, a.logoCur.bottom + 88};
        c.drawText(a.banner, b, a.theme.fontSmall, RGB(255, 190, 90));
    }

    DarkButton b;
    b.rc = a.rcInstallBtn; b.text = utf8ToWide(a.ic.texts.installButton);
    b.accent = true; b.hover = a.hoverBtn == 1;
    b.paint(c, a.theme);

    if (a.ic.showMoreOptions) {
        DarkButton mb;
        mb.rc = a.rcMoreBtn;
        mb.text = utf8ToWide(a.moreOptions ? a.ic.texts.lessOptions : a.ic.texts.moreOptions);
        mb.hover = a.hoverBtn == 4;
        mb.paint(c, a.theme);
    }
    if (a.moreOptions) {
        RECT lab = {40, cy - ph + 14, 240, cy - ph + 40};
        c.drawText(utf8ToWide(a.ic.texts.installDirLabel), lab, a.theme.font, a.theme.dim,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        DarkButton bb;
        bb.rc = a.rcBrowseBtn; bb.text = utf8ToWide(a.ic.texts.browseButton);
        bb.hover = a.hoverBtn == 2;
        bb.paint(c, a.theme);
    }
}

static void drawInstalling(Canvas& c, App& a) {
    int W = c.W(), H = c.H();
    if (a.logo) c.drawImageStretch(a.logo, a.logoCur);
    RECT title = {a.logoCur.right + 8, a.logoCur.top, W - 60, a.logoCur.bottom};
    c.drawText(utf8ToWide(a.ic.appName) + L" — " + utf8ToWide(a.ic.texts.installingTitle), title,
               a.theme.fontBig, a.theme.text, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    if (a.videoFailed) {
        c.fillRect(RGB(24, 24, 26), a.videoRect);
        Gdiplus::Pen pen(Gdiplus::Color(60, 60, 62), 1.0f);
        c.g->DrawRectangle(&pen, (INT)a.videoRect.left, (INT)a.videoRect.top,
                           (INT)(a.videoRect.right - a.videoRect.left), (INT)(a.videoRect.bottom - a.videoRect.top));
        if (a.ic.video.fallbackMode == "image" && a.logo) {
            c.drawImage(a.logo, a.videoRect);
        } else {
            std::wstring ft = a.ic.video.fallbackText.empty() ? L"宣传视频暂不可用" : utf8ToWide(a.ic.video.fallbackText);
            c.drawText(ft, a.videoRect, a.theme.font, a.theme.dim);
        }
    }

    EngineStatus stt = a.engine.status();
    RECT sr = {60, a.videoRect.bottom + 8, W - 60, a.videoRect.bottom + 36};
    c.drawText(stt.text, sr, a.theme.font, a.theme.text);
    DarkProgress p;
    p.value = stt.percent;
    p.rc = {60, a.videoRect.bottom + 52, W - 60, a.videoRect.bottom + 64};
    p.paint(c, a.theme, true);
}

static void drawDone(Canvas& c, App& a) {
    int W = c.W(), H = c.H();
    if (a.logo) c.drawImage(a.logo, a.logoCur);
    RECT name = {a.logoCur.left - 200, a.logoCur.bottom + 4, a.logoCur.right + 200, a.logoCur.bottom + 40};
    c.drawText(utf8ToWide(a.ic.texts.doneTitle), name, a.theme.fontBig, a.theme.text);

    a.chkOpen.paint(c, a.theme);
    DarkButton b;
    b.rc = a.rcFinishBtn; b.text = utf8ToWide(a.ic.texts.finishButton); b.accent = true;
    b.hover = a.hoverBtn == 3;
    b.paint(c, a.theme);

    RECT dr = {50, a.rcFinishBtn.bottom + 10, W - 50, H - 16};
    c.drawText(a.doneDetail, dr, a.theme.fontSmall, a.theme.dim,
               DT_LEFT | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS);
}

static void drawFailed(Canvas& c, App& a) {
    int W = c.W(), H = c.H();
    RECT t = {60, 60, W - 60, 120};
    c.drawText(utf8ToWide(a.ic.texts.failTitle), t, a.theme.fontBig, RGB(255, 90, 90));
    RECT d = {60, 130, W - 60, a.rcInstallBtn.top - 10};
    c.drawText(a.failDetail, d, a.theme.fontSmall, a.theme.text, DT_LEFT | DT_TOP | DT_WORDBREAK);
    DarkButton b;
    b.rc = a.rcInstallBtn; b.text = utf8ToWide(a.ic.texts.failRetry); b.accent = true;
    b.hover = a.hoverBtn == 1;
    b.paint(c, a.theme);
}

static void paintAll() {
    App& a = *g_app;
    Canvas c(a.hwnd);
    c.fillRect(a.theme.bg, c.rc);
    Gdiplus::Pen pen(Gdiplus::Color(60, 60, 62), 1.0f);
    c.g->DrawRectangle(&pen, 0, 0, c.W() - 1, c.H() - 1);
    DarkButton x;
    x.rc = a.rcCloseBtn; x.text = L"✕";
    x.hover = a.hoverBtn == 9;
    x.paint(c, a.theme);

    switch (a.st) {
    case S_IDLE: drawIdle(c, a); break;
    case S_INSTALLING: drawInstalling(c, a); break;
    case S_DONE: drawDone(c, a); break;
    case S_FAILED: drawFailed(c, a); break;
    }
}

// ---------------- 交互 ----------------
static bool pickFolder(HWND owner, std::wstring& out) {
    IFileDialog* dlg = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_IFileDialog, (void**)&dlg))) {
        DWORD opts = 0;
        dlg->GetOptions(&opts);
        dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
        HRESULT hr = dlg->Show(owner);
        if (SUCCEEDED(hr)) {
            IShellItem* item = nullptr;
            if (SUCCEEDED(dlg->GetResult(&item))) {
                PWSTR p = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) {
                    out = p;
                    CoTaskMemFree(p);
                }
                item->Release();
            }
        }
        dlg->Release();
        return !out.empty();
    }
    BROWSEINFOW bi = {0};
    bi.hwndOwner = owner;
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return false;
    wchar_t buf[MAX_PATH] = {0};
    if (SHGetPathFromIDListW(pidl, buf)) out = buf;
    CoTaskMemFree(pidl);
    return !out.empty();
}

static bool validateDir(const std::wstring& s, std::wstring& err) {
    if (s.size() < 3 || s[1] != L':') { err = L"请填写绝对路径（如 D:\\KeepGoing）。"; return false; }
    if (s.size() == 3 && s[2] == L'\\') { err = L"不能安装到磁盘根目录。"; return false; }
    if (s.size() > 200) { err = L"路径过长，请更换安装目录。"; return false; }
    if (s.find(L'?') != std::wstring::npos || s.find(L'*') != std::wstring::npos ||
        s.find(L'\"') != std::wstring::npos || s.find(L'<') != std::wstring::npos ||
        s.find(L'>') != std::wstring::npos || s.find(L'|') != std::wstring::npos) {
        err = L"路径包含非法字符。"; return false;
    }
    return true;
}

static void startInstall() {
    App& a = *g_app;
    if (a.vc.buildProfile == "test") {
        MessageBoxW(a.hwnd, utf8ToWide(a.ic.texts.testBanner).c_str(), utf8ToWide(a.ic.appName).c_str(),
                    MB_OK | MB_ICONWARNING);
        return;
    }
    std::wstring dir = a.installDirText();
    if (a.ic.allowChangeInstallDir) {
        std::wstring err;
        if (!validateDir(dir, err)) {
            MessageBoxW(a.hwnd, err.c_str(), utf8ToWide(a.ic.appName).c_str(), MB_OK | MB_ICONWARNING);
            return;
        }
    } else {
        dir = expandEnv(utf8ToWide(a.ic.defaultInstallDir));
    }
    a.currentInstallDir = normalizePath(dir);

    a.st = S_INSTALLING;
    a.videoFailed = false;
    a.moreOptions = false;
    a.hoverBtn = 0;
    SetWindowPos(a.hwnd, nullptr, 0, 0, a.ic.winW, a.ic.winH, SWP_NOMOVE | SWP_NOZORDER);
    layout(a);

    // 播放视频（静音；失败只切换备用内容，安装继续）
    VideoConfig vc;
    vc.file = combine(tempDir(L"KeepGoing_Setup_tmp"), replaceAll(utf8ToWide(a.ic.video.file), L"/", L"\\"));
    vc.scaling = a.ic.video.scaling;
    vc.autoPlay = a.ic.video.autoPlay;
    vc.loop = a.ic.video.loop;
    vc.muted = a.ic.video.muted;
    vc.stopOnComplete = a.ic.video.stopOnComplete;
    vc.backend = a.ic.video.backend;
    vc.volume = a.ic.video.volume;
    a.player.create(a.hwnd, a.hinst, vc, [&](VideoState s, const std::wstring&) {
        if (s == VideoState::Failed) {
            a.videoFailed = true;
            InvalidateRect(a.hwnd, nullptr, FALSE);
        }
    });
    if (a.player.hwnd()) a.player.setRect(a.videoRect);

    InstallContext ctx;
    ctx.ic = a.ic;
    ctx.vc = a.vc;
    ctx.rc = a.rc;
    ctx.installDir = a.currentInstallDir;
    a.engine.start(ctx);
    SetTimer(a.hwnd, 1, 30, nullptr);
}

static void finishInstall() {
    App& a = *g_app;
    if (a.openChecked) {
        std::wstring exe = resolvePath(a.currentInstallDir, a.ic.launchExe);
        // 若配置的启动文件是内置 node.exe，但实际复用/跳过了 Node（如系统 Node），
        // 改用安装记录中的 node.exe，保证「立即打开」一定可用。
        if (lower(normalizePath(exe)) ==
            lower(normalizePath(combine(a.currentInstallDir, L"runtime\\node\\node.exe")))) {
            InstallRecord rec;
            if (rec.loadFrom(a.currentInstallDir, a.ic.recordDirName) && !rec.node.exe.empty())
                exe = rec.node.exe;
        }
        std::wstring cwd = resolvePath(a.currentInstallDir, a.ic.launchCwd);
        std::wstring args = utf8ToWide(a.ic.launchArgs);
        if (!launchDetached(exe, args, cwd)) {
            MessageBoxW(a.hwnd, (L"启动失败：" + exe + L" " + args).c_str(),
                        utf8ToWide(a.ic.appName).c_str(), MB_OK | MB_ICONWARNING);
        } else if (!a.ic.launchOpenUrl.empty()) {
            // 等服务就绪后打开本地地址（如 http://127.0.0.1:8081）
            if (a.ic.launchUrlDelayMs > 0) Sleep((DWORD)a.ic.launchUrlDelayMs);
            ShellExecuteW(nullptr, L"open", utf8ToWide(a.ic.launchOpenUrl).c_str(),
                          nullptr, nullptr, SW_SHOWNORMAL);
        }
    }
    PostQuitMessage(0);
}

// ---------------- 消息处理 ----------------
static LRESULT CALLBACK wndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    App& a = *g_app;
    switch (m) {
    case WM_CREATE:
        SetTimer(h, 2, 16, nullptr);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(h, &ps);
        paintAll();
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_SIZE:
        layout(a);
        if (a.player.hwnd() && a.st == S_INSTALLING) a.player.setRect(a.videoRect);
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_TIMER:
        if (w == 1 || w == 2) {
            if (a.animStart) {
                double t = (double)(nowMs() - a.animStart) / 320.0;
                if (t >= 1.0) { t = 1.0; a.animStart = 0; }
                a.logoCur.left = a.logoFrom.left + (LONG)((a.logoTo.left - a.logoFrom.left) * t);
                a.logoCur.top = a.logoFrom.top + (LONG)((a.logoTo.top - a.logoFrom.top) * t);
                a.logoCur.right = a.logoFrom.right + (LONG)((a.logoTo.right - a.logoFrom.right) * t);
                a.logoCur.bottom = a.logoFrom.bottom + (LONG)((a.logoTo.bottom - a.logoFrom.bottom) * t);
            }
            if (a.st == S_INSTALLING) {
                a.player.pump();
                EngineStatus stt = a.engine.status();
                if (stt.state == 2) {
                    KillTimer(h, 1);
                    if (a.ic.video.stopOnComplete) a.player.stop();
                    a.st = S_DONE;
                    a.doneDetail = stt.detail;
                    layout(a);
                } else if (stt.state == 3) {
                    KillTimer(h, 1);
                    if (a.ic.video.stopOnComplete) a.player.stop();
                    a.st = S_FAILED;
                    a.failDetail = stt.detail;
                } else if (stt.state == 4) {
                    KillTimer(h, 1);
                    if (a.ic.video.stopOnComplete) a.player.stop();
                    a.st = S_IDLE;
                    layout(a);
                    MessageBoxW(h, stt.detail, utf8ToWide(a.ic.appName).c_str(), MB_OK | MB_ICONINFORMATION);
                }
            }
            InvalidateRect(h, nullptr, FALSE);
        }
        return 0;
    case WM_MOUSEMOVE: {
        POINT p = {(short)LOWORD(l), (short)HIWORD(l)};
        int hv = 0;
        if (PtInRect(&a.rcCloseBtn, p)) hv = 9;
        else if (a.st == S_IDLE || a.st == S_FAILED) {
            if (PtInRect(&a.rcInstallBtn, p)) hv = 1;
            else if (a.moreOptions && PtInRect(&a.rcBrowseBtn, p)) hv = 2;
            else if (a.ic.showMoreOptions && PtInRect(&a.rcMoreBtn, p)) hv = 4;
        } else if (a.st == S_DONE && PtInRect(&a.rcFinishBtn, p)) hv = 3;
        if (hv != a.hoverBtn) {
            a.hoverBtn = hv;
            InvalidateRect(h, nullptr, FALSE);
        }
        return 0;
    }
    case WM_LBUTTONDOWN: {
        SetCapture(h);
        return 0;
    }
    case WM_LBUTTONUP: {
        POINT p = {(short)LOWORD(l), (short)HIWORD(l)};
        ReleaseCapture();
        if (PtInRect(&a.rcCloseBtn, p)) {
            if (a.st == S_INSTALLING) {
                if (MessageBoxW(h, utf8ToWide(a.ic.texts.cancelConfirm).c_str(), utf8ToWide(a.ic.appName).c_str(),
                                MB_YESNO | MB_ICONQUESTION) == IDYES)
                    a.engine.requestCancel();
            } else {
                PostQuitMessage(0);
            }
            return 0;
        }
        if (a.st == S_IDLE) {
            if (PtInRect(&a.rcInstallBtn, p)) { startInstall(); return 0; }
            if (a.ic.showMoreOptions && PtInRect(&a.rcMoreBtn, p)) {
                a.moreOptions = !a.moreOptions;
                int hh = a.ic.winH + (a.moreOptions ? 150 : 0);
                RECT wr;
                GetWindowRect(h, &wr);
                SetWindowPos(h, nullptr, wr.left, wr.top, a.ic.winW, hh, SWP_NOZORDER);
                layout(a);
                InvalidateRect(h, nullptr, FALSE);
                return 0;
            }
            if (a.moreOptions && PtInRect(&a.rcBrowseBtn, p)) {
                std::wstring dir;
                if (pickFolder(h, dir)) a.editDir.setText(dir);
                return 0;
            }
        } else if (a.st == S_DONE) {
            if (PtInRect(&a.rcFinishBtn, p)) { finishInstall(); return 0; }
            if (a.chkOpen.hit(p)) {
                a.openChecked = !a.openChecked;
                InvalidateRect(h, nullptr, FALSE);
                return 0;
            }
        } else if (a.st == S_FAILED) {
            if (PtInRect(&a.rcInstallBtn, p)) {
                a.st = S_IDLE;
                layout(a);
                InvalidateRect(h, nullptr, FALSE);
                return 0;
            }
        }
        return 0;
    }
    case WM_KEYDOWN:
        if (w == VK_ESCAPE && a.st != S_INSTALLING) PostQuitMessage(0);
        return 0;
    case WM_CLOSE:
        if (a.st == S_INSTALLING) {
            if (MessageBoxW(h, utf8ToWide(a.ic.texts.cancelConfirm).c_str(), utf8ToWide(a.ic.appName).c_str(),
                            MB_YESNO | MB_ICONQUESTION) == IDYES)
                a.engine.requestCancel();
            return 0;
        }
        PostQuitMessage(0);
        return 0;
    case WM_NCHITTEST: {
        LRESULT r = DefWindowProcW(h, m, w, l);
        if (r == HTCLIENT) return HTCAPTION;
        return r;
    }
    case WM_DESTROY:
        KillTimer(h, 1);
        KillTimer(h, 2);
        PostQuitMessage(0);
        return 0;
    }
    if (m == MCIWNDM_NOTIFYMODE) { a.player.onMciNotify(l); return 0; }
    return DefWindowProcW(h, m, w, l);
}

// ---------------- 入口 ----------------
int WINAPI wWinMain(HINSTANCE hinst, HINSTANCE, LPWSTR, int) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ULONG_PTR gdiToken = 0;
    Gdiplus::GdiplusStartupInput gdiIn;
    Gdiplus::GdiplusStartup(&gdiToken, &gdiIn, nullptr);

    App a;
    g_app = &a;
    a.hinst = hinst;

    std::string err;
    if (!loadInstallerConfig(loadTextResource(hinst, L"INSTALLER_CFG"), a.ic, err) ||
        !loadVersionConfig(loadTextResource(hinst, L"VERSION_CFG"), a.vc, err) ||
        !loadRuntimeConfig(loadTextResource(hinst, L"RUNTIME_CFG"), a.rc, err)) {
        MessageBoxA(nullptr, err.c_str(), "Keep Going 安装器配置错误", MB_OK | MB_ICONERROR);
        return 1;
    }
    logLine(L"安装器启动 " + utf8ToWide(a.vc.installerVersion) + L" profile=" + utf8ToWide(a.vc.buildProfile));

    // 解压界面资源（Logo/视频）到临时目录
    std::wstring tmp = tempDir(L"KeepGoing_Setup_tmp");
    Payload payload;
    if (payload.open()) {
        std::vector<std::string> list;
        payload.extractAll("Resources/", tmp, nullptr, &list);
    }
    std::wstring logoPath = combine(tmp, replaceAll(utf8ToWide(a.ic.logo.file), L"/", L"\\"));
    a.logo = loadImage(logoPath);

    a.theme.create(utf8ToWide(a.ic.fontName), utf8ToWide(a.ic.fallbackFont));
    a.theme.accent = parseColor(a.ic.accentColor, a.theme.accent);

    if (a.vc.buildProfile == "test") a.banner = utf8ToWide(a.ic.texts.testBanner);
    else if (a.vc.buildProfile == "demo") a.banner = utf8ToWide(a.ic.texts.demoBanner);

    WNDCLASSW wc = {0};
    wc.lpfnWndProc = wndProc;
    wc.hInstance = hinst;
    wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
    wc.lpszClassName = L"KeepGoingSetupWnd";
    RegisterClassW(&wc);

    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    a.hwnd = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, utf8ToWide(a.ic.winTitle).c_str(),
                             WS_POPUP, (sw - a.ic.winW) / 2, (sh - a.ic.winH) / 2,
                             a.ic.winW, a.ic.winH, nullptr, nullptr, hinst, nullptr);
    if (!a.hwnd) return 1;

    layout(a);
    a.editDir.create(a.hwnd, hinst, {40, a.ic.winH - 150 + 16, a.ic.winW - 220, a.ic.winH - 150 + 44},
                     expandEnv(utf8ToWide(a.ic.defaultInstallDir)), a.theme);

    ShowWindow(a.hwnd, SW_SHOW);
    UpdateWindow(a.hwnd);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    a.engine.join();
    a.player.stop();
    removeDirRecursive(tmp);

    if (a.logo) delete a.logo;
    a.theme.destroy();
    Gdiplus::GdiplusShutdown(gdiToken);
    CoUninitialize();
    return 0;
}
