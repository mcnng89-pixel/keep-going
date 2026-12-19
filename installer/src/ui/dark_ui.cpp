// dark_ui.cpp — 自绘控件实现
#include "dark_ui.h"
#include "../common/util.h"

namespace kg {

void UiTheme::create(const std::wstring& name, const std::wstring& fallback) {
    destroy();
    auto make = [&](int px, bool bold) {
        LOGFONTW lf = {0};
        lf.lfHeight = -px;
        lf.lfWeight = bold ? FW_BOLD : FW_NORMAL;
        lf.lfQuality = CLEARTYPE_QUALITY;
        lf.lfCharSet = DEFAULT_CHARSET;
        wcsncpy(lf.lfFaceName, name.c_str(), 31);
        HFONT h = CreateFontIndirectW(&lf);
        if (!h && !fallback.empty()) {
            wcsncpy(lf.lfFaceName, fallback.c_str(), 31);
            h = CreateFontIndirectW(&lf);
        }
        return h;
    };
    font = make(16, false);
    fontBig = make(24, true);
    fontSmall = make(13, false);
}
void UiTheme::destroy() {
    if (font) DeleteObject(font);
    if (fontBig) DeleteObject(fontBig);
    if (fontSmall) DeleteObject(fontSmall);
    font = fontBig = fontSmall = nullptr;
}

COLORREF parseColor(const std::string& hex, COLORREF def) {
    if (hex.size() < 7 || hex[0] != '#') return def;
    auto hexv = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return 0;
    };
    int r = hexv(hex[1]) * 16 + hexv(hex[2]);
    int g = hexv(hex[3]) * 16 + hexv(hex[4]);
    int b = hexv(hex[5]) * 16 + hexv(hex[6]);
    return RGB(r, g, b);
}

Gdiplus::Image* loadImage(const std::wstring& path) {
    if (!fileExists(path)) return nullptr;
    return new Gdiplus::Image(path.c_str());
}

// ---------------- Canvas ----------------
Canvas::Canvas(HWND hwnd) : hwnd_(hwnd) {
    HDC hdc = GetDC(hwnd_);
    GetClientRect(hwnd_, &rc);
    mem_ = CreateCompatibleDC(hdc);
    bmp_ = CreateCompatibleBitmap(hdc, W(), H());
    old_ = (HBITMAP)SelectObject(mem_, bmp_);
    g = new Gdiplus::Graphics(mem_);
    g->SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    ReleaseDC(hwnd_, hdc);
}
Canvas::~Canvas() {
    delete g;
    HDC hdc = GetDC(hwnd_);
    BitBlt(hdc, 0, 0, W(), H(), mem_, 0, 0, SRCCOPY);
    SelectObject(mem_, old_);
    DeleteObject(bmp_);
    DeleteDC(mem_);
    ReleaseDC(hwnd_, hdc);
}
static Gdiplus::SolidBrush* unused_() { return nullptr; }
void Canvas::fillRect(COLORREF c, const RECT& r) {
    Gdiplus::SolidBrush b(Gdiplus::Color(GetRValue(c), GetGValue(c), GetBValue(c)));
    g->FillRectangle(&b, (INT)r.left, (INT)r.top, (INT)(r.right - r.left), (INT)(r.bottom - r.top));
}
void Canvas::fillRound(COLORREF c, const RECT& r, int radius) {
    Gdiplus::SolidBrush b(Gdiplus::Color(GetRValue(c), GetGValue(c), GetBValue(c)));
    Gdiplus::GraphicsPath p;
    int w = r.right - r.left, h = r.bottom - r.top;
    if (w <= 0 || h <= 0) return;
    int d = radius * 2;
    if (d > w) d = w;
    if (d > h) d = h;
    p.AddArc(r.left, r.top, d, d, 180, 90);
    p.AddArc(r.right - d, r.top, d, d, 270, 90);
    p.AddArc(r.right - d, r.bottom - d, d, d, 0, 90);
    p.AddArc(r.left, r.bottom - d, d, d, 90, 90);
    p.CloseFigure();
    g->FillPath(&b, &p);
}
void Canvas::drawText(const std::wstring& s, const RECT& r, HFONT f, COLORREF c, UINT fmt) {
    HGDIOBJ old = SelectObject(mem_, f);
    SetTextColor(mem_, c);
    SetBkMode(mem_, TRANSPARENT);
    RECT rr = r;
    DrawTextW(mem_, s.c_str(), (int)s.size(), &rr, fmt);
    SelectObject(mem_, old);
}
void Canvas::drawImage(Gdiplus::Image* img, const RECT& dst) {
    if (!img) return;
    int dw = dst.right - dst.left, dh = dst.bottom - dst.top;
    double iw = (double)img->GetWidth(), ih = (double)img->GetHeight();
    if (iw <= 0 || ih <= 0) return;
    double s = (double)dw / iw < (double)dh / ih ? (double)dw / iw : (double)dh / ih;
    int w = (int)(iw * s), h = (int)(ih * s);
    g->DrawImage(img, dst.left + (dw - w) / 2, dst.top + (dh - h) / 2, w, h);
}
void Canvas::drawImageStretch(Gdiplus::Image* img, const RECT& dst) {
    if (!img) return;
    g->DrawImage(img, (INT)dst.left, (INT)dst.top, (INT)(dst.right - dst.left), (INT)(dst.bottom - dst.top));
}

// ---------------- 按钮 ----------------
bool DarkButton::hit(POINT p) const {
    return enabled && PtInRect(&rc, p);
}
void DarkButton::paint(Canvas& c, UiTheme& t) {
    COLORREF bg = accent ? t.accent : t.panel;
    if (down) bg = accent ? RGB(180, 80, 0) : RGB(50, 50, 52);
    else if (hover) bg = accent ? RGB(255, 150, 40) : RGB(52, 52, 55);
    if (!enabled) bg = RGB(60, 60, 62);
    c.fillRound(bg, rc, 8);
    c.drawText(text, rc, t.font, enabled ? RGB(255, 255, 255) : RGB(120, 120, 120));
}

// ---------------- 复选块 ----------------
bool DarkCheckbox::hit(POINT p) const {
    RECT box = {rc.left, rc.top, rc.left + 22, rc.top + 22};
    return PtInRect(&box, p);
}
void DarkCheckbox::paint(Canvas& c, UiTheme& t) {
    RECT box = {rc.left, rc.top, rc.left + 22, rc.top + 22};
    c.fillRound(checked ? t.accent : RGB(50, 50, 52), box, 4);
    if (checked) {
        // 画对勾
        Gdiplus::Pen pen(Gdiplus::Color(255, 255, 255), 2.4f);
        c.g->DrawLine(&pen, (INT)(box.left + 5), (INT)(box.top + 12), (INT)(box.left + 9), (INT)(box.top + 16));
        c.g->DrawLine(&pen, (INT)(box.left + 9), (INT)(box.top + 16), (INT)(box.left + 17), (INT)(box.top + 6));
    }
    RECT txt = {rc.left + 30, rc.top - 3, rc.right, rc.bottom + 3};
    c.drawText(text, txt, t.font, checked ? t.text : t.dim, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

// ---------------- 进度条 ----------------
void DarkProgress::paint(Canvas& c, UiTheme& t, bool showPercent) {
    RECT track = rc;
    c.fillRound(RGB(45, 45, 48), track, 10);
    int w = track.right - track.left;
    int v = value > 1000 ? 1000 : (value < 0 ? 0 : value);
    int fw = (int)((long long)w * v / 1000);
    if (fw > 0) {
        RECT fill = {track.left, track.top, track.left + fw, track.bottom};
        c.fillRound(t.accent, fill, 10);
    }
    if (showPercent) {
        wchar_t buf[16];
        swprintf(buf, 16, L"%d%%", v / 10);
        RECT txt = {track.left, track.top - 28, track.right, track.bottom};
        c.drawText(buf, txt, t.fontBig, t.text);
    }
}

// ---------------- 深色输入框 ----------------
LRESULT CALLBACK DarkEdit::proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    DarkEdit* e = (DarkEdit*)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (m == WM_CTLCOLOREDIT) {
        if (e && e->bgBrush_) {
            SetTextColor((HDC)w, RGB(235, 235, 235));
            SetBkColor((HDC)w, RGB(28, 28, 30));
            return (LRESULT)e->bgBrush_;
        }
    }
    return e && e->oldProc_ ? CallWindowProcW(e->oldProc_, h, m, w, l) : DefWindowProcW(h, m, w, l);
}
bool DarkEdit::create(HWND parent, HINSTANCE hinst, const RECT& r, const std::wstring& text, UiTheme& t) {
    hwnd_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", text.c_str(),
                            WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                            r.left, r.top, r.right - r.left, r.bottom - r.top,
                            parent, nullptr, hinst, nullptr);
    if (!hwnd_) return false;
    bgBrush_ = CreateSolidBrush(RGB(28, 28, 30));
    oldProc_ = (WNDPROC)SetWindowLongPtrW(hwnd_, GWLP_WNDPROC, (LONG_PTR)proc);
    SetWindowLongPtrW(hwnd_, GWLP_USERDATA, (LONG_PTR)this);
    SendMessageW(hwnd_, WM_SETFONT, (WPARAM)t.font, TRUE);
    return true;
}
std::wstring DarkEdit::text() const {
    if (!hwnd_) return L"";
    int n = GetWindowTextLengthW(hwnd_);
    std::wstring s(n, 0);
    GetWindowTextW(hwnd_, &s[0], n + 1);
    return s;
}
void DarkEdit::setText(const std::wstring& s) { if (hwnd_) SetWindowTextW(hwnd_, s.c_str()); }
void DarkEdit::setEnabled(bool e) { if (hwnd_) EnableWindow(hwnd_, e ? TRUE : FALSE); }

} // namespace kg
