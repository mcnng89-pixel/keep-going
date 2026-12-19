// dark_ui.h — 黑色沉浸式自绘控件（安装器/卸载器共用界面模块）
#pragma once
#include <windows.h>
#include <wtypes.h>   // MinGW 需要：gdiplus 头文件使用 PROPID
#include <gdiplus.h>
#include <string>
#include <vector>

namespace kg {

struct UiTheme {
    COLORREF bg = RGB(16, 16, 16);
    COLORREF panel = RGB(32, 32, 34);
    COLORREF accent = RGB(255, 122, 0);      // 由配置 #RRGGBB 解析
    COLORREF text = RGB(235, 235, 235);
    COLORREF dim = RGB(150, 150, 150);
    HFONT font = nullptr;                    // 常规
    HFONT fontBig = nullptr;                 // 标题
    HFONT fontSmall = nullptr;               // 提示
    void create(const std::wstring& name, const std::wstring& fallback);
    void destroy();
};

// 双缓冲画布
class Canvas {
public:
    Canvas(HWND hwnd);
    ~Canvas();
    Gdiplus::Graphics* g;
    RECT rc;
    int W() const { return rc.right - rc.left; }
    int H() const { return rc.bottom - rc.top; }
    void fillRect(COLORREF c, const RECT& r);
    void fillRound(COLORREF c, const RECT& r, int radius);
    void drawText(const std::wstring& s, const RECT& r, HFONT f, COLORREF c,
                  UINT fmt = DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    void drawImage(Gdiplus::Image* img, const RECT& dst);   // 等比缩放居中
    void drawImageStretch(Gdiplus::Image* img, const RECT& dst);
private:
    HWND hwnd_;
    HDC mem_;
    HBITMAP bmp_, old_;
};

// 圆角按钮
class DarkButton {
public:
    int id = 0;
    RECT rc = {0,0,0,0};
    std::wstring text;
    bool enabled = true, hover = false, down = false, accent = false;
    void paint(Canvas& c, UiTheme& t);
    bool hit(POINT p) const;
};

// 复选块
class DarkCheckbox {
public:
    RECT rc = {0,0,0,0};
    std::wstring text;
    bool checked = false, hover = false;
    void paint(Canvas& c, UiTheme& t);
    bool hit(POINT p) const;
};

// 进度条（真实值 0..1000）
class DarkProgress {
public:
    RECT rc = {0,0,0,0};
    int value = 0;   // 0..1000
    void paint(Canvas& c, UiTheme& t, bool showPercent);
};

// 深色输入框封装（原生 EDIT）
class DarkEdit {
public:
    bool create(HWND parent, HINSTANCE hinst, const RECT& r, const std::wstring& text, UiTheme& t);
    HWND hwnd() const { return hwnd_; }
    std::wstring text() const;
    void setText(const std::wstring& s);
    void setEnabled(bool e);
private:
    HWND hwnd_ = nullptr;
    HBRUSH bgBrush_ = nullptr;
    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
    WNDPROC oldProc_ = nullptr;
};

// 图片加载（GDI+ PNG/JPEG/BMP）
Gdiplus::Image* loadImage(const std::wstring& path);
COLORREF parseColor(const std::string& hex, COLORREF def);

} // namespace kg
