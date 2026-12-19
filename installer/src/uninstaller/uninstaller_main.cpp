// uninstaller_main.cpp — Keep Going 卸载器主界面（独立 EXE，不依赖主程序与 Node.js）
#include <windows.h>
#include <wtypes.h>
#include <gdiplus.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <vector>
#include "../common/util.h"
#include "../common/resource.h"
#include "../common/config.h"
#include "../ui/dark_ui.h"
#include "../core/uninstaller_engine.h"

using namespace kg;

enum UState { U_IDLE, U_NOTFOUND, U_UNINSTALLING, U_DONE, U_FAILED };

struct UApp {
    HINSTANCE hinst = nullptr;
    HWND hwnd = nullptr;
    UninstallerConfig uc;
    VersionConfig vc;
    UiTheme theme;
    Gdiplus::Image* logo = nullptr;

    UninstallerEngine engine;
    UState st = U_IDLE;
    bool removeNode = false;
    bool allowUserDataDelete = false;
    bool relocated = false;             // 是否从安装目录复制到临时目录运行
    std::wstring installDir;
    std::wstring doneDetail, failDetail;
    int hoverBtn = 0;

    RECT rcUninstallBtn, rcFinishBtn, rcBrowseBtn, rcCloseBtn;
    DarkCheckbox chkNode;
    DarkProgress prog;
};

static UApp* g_u = nullptr;

// ---------------- 布局 ----------------
static void ulayout(UApp& a) {
    RECT rc;
    GetClientRect(a.hwnd, &rc);
    int W = rc.right, H = rc.bottom;
    a.rcCloseBtn = {W - 42, 8, W - 14, 34};
    a.rcUninstallBtn = {W / 2 - 110, 300, W / 2 + 110, 348};
    a.rcFinishBtn = {W / 2 - 100, H - 90, W / 2 + 100, H - 42};
    a.rcBrowseBtn = {W / 2 - 100, H - 120, W / 2 + 100, H - 80};
    a.chkNode.rc = {W / 2 - 118, 358, W / 2 + 118, 386};
    a.prog.rc = {50, 260, W - 50, 272};
}

// ---------------- 绘制 ----------------
static void drawLogo(UApp& a, Canvas& c) {
    RECT lr = {c.W() / 2 - 48, 26, c.W() / 2 + 48, 122};
    if (a.logo) c.drawImage(a.logo, lr);
    else c.drawText(utf8ToWide(a.uc.appName), lr, a.theme.fontBig, a.theme.accent);
    RECT name = {c.W() / 2 - 200, 122, c.W() / 2 + 200, 152};
    c.drawText(utf8ToWide(a.uc.appName), name, a.theme.fontBig, a.theme.text);
    RECT ver = {c.W() / 2 - 200, 152, c.W() / 2 + 200, 174};
    c.drawText(L"v" + utf8ToWide(a.vc.appVersion), ver, a.theme.fontSmall, a.theme.dim);
}

static void upaint() {
    UApp& a = *g_u;
    Canvas c(a.hwnd);
    c.fillRect(a.theme.bg, c.rc);
    Gdiplus::Pen pen(Gdiplus::Color(60, 60, 62), 1.0f);
    c.g->DrawRectangle(&pen, 0, 0, c.W() - 1, c.H() - 1);
    DarkButton x;
    x.rc = a.rcCloseBtn; x.text = L"✕"; x.hover = a.hoverBtn == 9;
    x.paint(c, a.theme);
    drawLogo(a, c);

    switch (a.st) {
    case U_IDLE: {
        RECT t = {40, 200, c.W() - 40, 250};
        c.drawText(utf8ToWide(a.uc.texts.title), t, a.theme.fontBig, a.theme.text);
        DarkButton b;
        b.rc = a.rcUninstallBtn; b.text = utf8ToWide(a.uc.texts.confirmTitle);
        b.accent = true; b.hover = a.hoverBtn == 1;
        b.paint(c, a.theme);
        a.chkNode.paint(c, a.theme);
        break;
    }
    case U_NOTFOUND: {
        RECT t = {40, 190, c.W() - 40, 240};
        c.drawText(utf8ToWide(a.uc.texts.notFoundTitle), t, a.theme.fontBig, RGB(255, 190, 90));
        RECT h = {40, 245, c.W() - 40, 275};
        c.drawText(utf8ToWide(a.uc.texts.notFoundHint), h, a.theme.font, a.theme.dim);
        DarkButton b;
        b.rc = a.rcBrowseBtn; b.text = utf8ToWide(a.uc.texts.browseButton);
        b.accent = true; b.hover = a.hoverBtn == 2;
        b.paint(c, a.theme);
        break;
    }
    case U_UNINSTALLING: {
        EngineStatus stt = a.engine.status();
        RECT t = {40, 200, c.W() - 40, 250};
        c.drawText(utf8ToWide(a.uc.texts.uninstallingTitle), t, a.theme.fontBig, a.theme.text);
        a.prog.value = stt.percent;
        a.prog.paint(c, a.theme, true);
        RECT d = {40, 290, c.W() - 40, 330};
        c.drawText(stt.text, d, a.theme.fontSmall, a.theme.dim);
        break;
    }
    case U_DONE: {
        RECT t = {40, 200, c.W() - 40, 250};
        c.drawText(utf8ToWide(a.uc.texts.doneTitle), t, a.theme.fontBig, a.theme.text);
        RECT d = {40, 258, c.W() - 40, a.rcFinishBtn.top - 8};
        c.drawText(a.doneDetail, d, a.theme.fontSmall, a.theme.dim, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS);
        DarkButton b;
        b.rc = a.rcFinishBtn; b.text = utf8ToWide(a.uc.texts.doneButton);
        b.accent = true; b.hover = a.hoverBtn == 3;
        b.paint(c, a.theme);
        break;
    }
    case U_FAILED: {
        RECT t = {40, 200, c.W() - 40, 250};
        c.drawText(utf8ToWide(a.uc.texts.failTitle), t, a.theme.fontBig, RGB(255, 90, 90));
        RECT d = {40, 258, c.W() - 40, a.rcFinishBtn.top - 8};
        c.drawText(a.failDetail, d, a.theme.fontSmall, a.theme.text, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS);
        DarkButton b;
        b.rc = a.rcFinishBtn; b.text = utf8ToWide(a.uc.texts.doneButton);
        b.accent = true; b.hover = a.hoverBtn == 3;
        b.paint(c, a.theme);
        break;
    }
    }
}

// ---------------- 目录定位 ----------------
static bool locateInstall(UApp& a) {
    // 1) 注册表
    std::wstring rest;
    HKEY root = parseRoot(utf8ToWide(a.uc.registryRoot), rest);
    std::wstring d = regReadString(root, rest, L"InstallDir");
    if (!d.empty() && dirExists(d)) { a.installDir = normalizePath(d); return true; }
    // 2) 卸载器自身位于安装目录内（.keepgoing 的上一级）
    std::wstring selfDir = exeDir();
    if (endsWith(lower(selfDir), L"\\" + lower(utf8ToWide(a.uc.recordDirName)))) {
        std::wstring cand = parentDir(selfDir);
        if (dirExists(cand)) { a.installDir = cand; return true; }
    }
    // 3) 卸载器就放在安装目录根下
    if (fileExists(combine(selfDir, L"install-record.json")) || dirExists(combine(selfDir, utf8ToWide(a.uc.recordDirName)))) {
        a.installDir = selfDir;
        return true;
    }
    return false;
}

static bool pickFolderDlg(HWND owner, std::wstring& out) {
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

// 若卸载器在安装目录内运行，先复制自身到临时目录再启动（否则删不掉自己）
static bool relocateIfNeeded(UApp& a) {
    std::wstring self = exePath();
    if (!pathWithin(a.installDir, self)) return true;
    std::wstring tmpExe = combine(tempDir(L"KeepGoing_Uninstaller_tmp"),
                                  L"KeepGoing_Uninstaller_" + utf8ToWide(randomToken(8)) + L".exe");
    if (!copyFileOver(self, tmpExe)) return false;
    std::wstring cmd = GetCommandLineW();
    std::vector<wchar_t> cmdv(cmd.begin(), cmd.end());
    cmdv.push_back(0);
    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION pi = {0};
    if (!CreateProcessW(tmpExe.c_str(), cmdv.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    ExitProcess(0);
    return true;
}

static void startUninstall() {
    UApp& a = *g_u;
    // 防误触二次确认
    if (MessageBoxW(a.hwnd, utf8ToWide(a.uc.texts.confirmBody).c_str(),
                    utf8ToWide(a.uc.texts.confirmTitle).c_str(),
                    MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
        return;
    // 用户数据删除的二次确认（默认配置关闭，不会触发）
    if (a.uc.userDataDeleteOnUninstall && a.uc.userDataPromptBeforeDelete) {
        if (MessageBoxW(a.hwnd, L"同时删除用户数据（配置与个人文件）？此操作不可逆。",
                        utf8ToWide(a.uc.texts.confirmTitle).c_str(),
                        MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES)
            a.allowUserDataDelete = true;
    }

    if (!relocateIfNeeded(a)) {
        MessageBoxW(a.hwnd, L"无法启动卸载流程（复制自身到临时目录失败）。",
                    utf8ToWide(a.uc.appName).c_str(), MB_OK | MB_ICONERROR);
        return;
    }

    a.st = U_UNINSTALLING;
    a.hoverBtn = 0;
    InvalidateRect(a.hwnd, nullptr, FALSE);

    UninstallContext ctx;
    ctx.uc = a.uc;
    ctx.vc = a.vc;
    ctx.installDir = a.installDir;
    ctx.removeNode = a.removeNode;
    ctx.allowUserDataDelete = a.allowUserDataDelete;
    a.engine.start(ctx);
    SetTimer(a.hwnd, 1, 30, nullptr);
}

// ---------------- 消息 ----------------
static LRESULT CALLBACK uwndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    UApp& a = *g_u;
    switch (m) {
    case WM_CREATE:
        SetTimer(h, 2, 30, nullptr);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(h, &ps);
        upaint();
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_TIMER:
        if (w == 1 || w == 2) {
            if (a.st == U_UNINSTALLING) {
                EngineStatus stt = a.engine.status();
                if (stt.state == 2) {
                    KillTimer(h, 1);
                    a.st = U_DONE;
                    a.doneDetail = stt.detail;
                } else if (stt.state == 3) {
                    KillTimer(h, 1);
                    a.st = U_FAILED;
                    a.failDetail = stt.detail;
                }
            }
            InvalidateRect(h, nullptr, FALSE);
        }
        return 0;
    case WM_MOUSEMOVE: {
        POINT p = {(short)LOWORD(l), (short)HIWORD(l)};
        int hv = 0;
        if (PtInRect(&a.rcCloseBtn, p)) hv = 9;
        else if (a.st == U_IDLE) {
            if (PtInRect(&a.rcUninstallBtn, p)) hv = 1;
        } else if (a.st == U_NOTFOUND) {
            if (PtInRect(&a.rcBrowseBtn, p)) hv = 2;
        } else if (a.st == U_DONE || a.st == U_FAILED) {
            if (PtInRect(&a.rcFinishBtn, p)) hv = 3;
        }
        if (hv != a.hoverBtn) { a.hoverBtn = hv; InvalidateRect(h, nullptr, FALSE); }
        return 0;
    }
    case WM_LBUTTONDOWN:
        SetCapture(h);
        return 0;
    case WM_LBUTTONUP: {
        POINT p = {(short)LOWORD(l), (short)HIWORD(l)};
        ReleaseCapture();
        if (PtInRect(&a.rcCloseBtn, p)) { PostQuitMessage(0); return 0; }
        if (a.st == U_IDLE) {
            if (PtInRect(&a.rcUninstallBtn, p)) { startUninstall(); return 0; }
            if (a.chkNode.hit(p)) {
                a.removeNode = !a.removeNode;
                InvalidateRect(h, nullptr, FALSE);
                return 0;
            }
        } else if (a.st == U_NOTFOUND) {
            if (PtInRect(&a.rcBrowseBtn, p)) {
                std::wstring dir;
                if (pickFolderDlg(h, dir)) {
                    a.installDir = normalizePath(dir);
                    a.st = U_IDLE;
                    InvalidateRect(h, nullptr, FALSE);
                }
                return 0;
            }
        } else if (a.st == U_DONE || a.st == U_FAILED) {
            if (PtInRect(&a.rcFinishBtn, p)) { PostQuitMessage(0); return 0; }
        }
        return 0;
    }
    case WM_KEYDOWN:
        if (w == VK_ESCAPE) PostQuitMessage(0);
        return 0;
    case WM_CLOSE:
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
    return DefWindowProcW(h, m, w, l);
}

// 内存流加载图片（Logo 内嵌于 RC 资源）
static Gdiplus::Image* imageFromMemory(const std::vector<unsigned char>& data) {
    if (data.empty()) return nullptr;
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, data.size());
    if (!hg) return nullptr;
    void* p = GlobalLock(hg);
    memcpy(p, data.data(), data.size());
    GlobalUnlock(hg);
    IStream* st = nullptr;
    if (FAILED(CreateStreamOnHGlobal(hg, TRUE, &st))) {
        GlobalFree(hg);
        return nullptr;
    }
    Gdiplus::Image* img = new Gdiplus::Image(st);
    st->Release();
    return img;
}

int WINAPI wWinMain(HINSTANCE hinst, HINSTANCE, LPWSTR, int) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ULONG_PTR gdiToken = 0;
    Gdiplus::GdiplusStartupInput gdiIn;
    Gdiplus::GdiplusStartup(&gdiToken, &gdiIn, nullptr);

    UApp a;
    g_u = &a;
    a.hinst = hinst;

    std::string err;
    if (!loadUninstallerConfig(loadTextResource(hinst, L"UNINSTALLER_CFG"), a.uc, err) ||
        !loadVersionConfig(loadTextResource(hinst, L"VERSION_CFG"), a.vc, err)) {
        MessageBoxA(nullptr, err.c_str(), "Keep Going 卸载器配置错误", MB_OK | MB_ICONERROR);
        return 1;
    }
    logLine(L"卸载器启动 " + utf8ToWide(a.vc.installerVersion));

    a.logo = imageFromMemory(loadBinaryResource(hinst, L"LOGO_PNG"));
    a.theme.create(L"Microsoft YaHei UI", L"Segoe UI");
    a.theme.accent = parseColor(a.uc.accentColor, a.theme.accent);

    if (!locateInstall(a)) a.st = U_NOTFOUND;

    WNDCLASSW wc = {0};
    wc.lpfnWndProc = uwndProc;
    wc.hInstance = hinst;
    wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
    wc.lpszClassName = L"KeepGoingUninstallWnd";
    RegisterClassW(&wc);

    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    a.hwnd = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, utf8ToWide(a.uc.appName).c_str(),
                             WS_POPUP, (sw - a.uc.winW) / 2, (sh - a.uc.winH) / 2,
                             a.uc.winW, a.uc.winH, nullptr, nullptr, hinst, nullptr);
    if (!a.hwnd) return 1;
    ulayout(a);
    ShowWindow(a.hwnd, SW_SHOW);
    UpdateWindow(a.hwnd);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    a.engine.join();
    // 若自身是临时副本，安排重启后删除
    if (a.relocated || startsWith(lower(exeDir()), lower(tempDir(L"KeepGoing_Uninstaller_tmp")))) {
        std::wstring self = exePath();
        MoveFileExW(self.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
        removeDirRecursive(tempDir(L"KeepGoing_Uninstaller_tmp"));
    }

    if (a.logo) delete a.logo;
    a.theme.destroy();
    Gdiplus::GdiplusShutdown(gdiToken);
    CoUninitialize();
    return 0;
}
