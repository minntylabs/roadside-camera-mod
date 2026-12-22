#include "win_ui.h"
#include <commctrl.h>
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace {
const char* PAGE_CLASS = "RoadsideCameraModPage";
const int FONT_PT = 11;
const int TAB_PT = 14, TITLE_PT = 14, BIG_PT = 13;
}  // namespace

void Ui::init(HINSTANCE i) {
    inst = i;
    HDC dc = GetDC(nullptr);
    dpi = GetDeviceCaps(dc, LOGPIXELSY);
    ReleaseDC(nullptr, dc);
    // Units are sized for 11 pt text at 100% scaling (96 dpi).
    NONCLIENTMETRICSA ncm{};
    ncm.cbSize = sizeof ncm;
    SystemParametersInfoA(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0);
    LOGFONTA lf = ncm.lfMessageFont;
    lf.lfHeight = -MulDiv(FONT_PT, dpi, 72);
    lf.lfWidth = 0;
    font = CreateFontIndirectA(&lf);
    auto sized = [&](int pt, LONG weight) {
        LOGFONTA f = lf;
        f.lfHeight = -MulDiv(pt, dpi, 72);
        f.lfWeight = weight;
        return CreateFontIndirectA(&f);
    };
    bold = sized(FONT_PT, FW_BOLD);
    title = sized(TITLE_PT, FW_BOLD);
    big = sized(BIG_PT, FW_BOLD);
    tab = sized(TAB_PT, lf.lfWeight);
}

void Ui::free() {
    for (HFONT* f : {&font, &bold, &title, &big, &tab}) {
        if (*f) DeleteObject(*f);
        *f = nullptr;
    }
}

HWND Ui::add(HWND parent, const char* cls, const char* text, DWORD style, int x, int y, int w, int h, int id,
             HFONT f) const {
    HWND c = CreateWindowExA(0, cls, text, WS_CHILD | WS_VISIBLE | style, px(x), px(y), px(w), px(h), parent,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst, nullptr);
    SendMessageA(c, WM_SETFONT, reinterpret_cast<WPARAM>(f ? f : font), FALSE);
    return c;
}

void draw_push_button(const DRAWITEMSTRUCT& d, HFONT f) {
    RECT r = d.rcItem;
    bool off = d.itemState & ODS_DISABLED, down = d.itemState & ODS_SELECTED;
    if (off) {   // flat with a thin grey border: clearly not clickable
        FillRect(d.hDC, &r, GetSysColorBrush(COLOR_BTNFACE));
        FrameRect(d.hDC, &r, GetSysColorBrush(COLOR_BTNSHADOW));
    } else {
        DrawFrameControl(d.hDC, &r, DFC_BUTTON, DFCS_BUTTONPUSH | (down ? DFCS_PUSHED : 0));
    }
    char text[64] = "";
    GetWindowTextA(d.hwndItem, text, sizeof text);
    if (down) OffsetRect(&r, 1, 1);
    HGDIOBJ old = SelectObject(d.hDC, f);
    SetBkMode(d.hDC, TRANSPARENT);
    SetTextColor(d.hDC, GetSysColor(off ? COLOR_GRAYTEXT : COLOR_BTNTEXT));
    DrawTextA(d.hDC, text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(d.hDC, old);
    if (d.itemState & ODS_FOCUS) {
        RECT fr = d.rcItem;
        InflateRect(&fr, -4, -4);
        DrawFocusRect(d.hDC, &fr);
    }
}

void draw_tab(const DRAWITEMSTRUCT& d, HFONT f) {
    bool chosen = d.itemState & ODS_SELECTED;
    char text[64] = "";
    TCITEMA it{};
    it.mask = TCIF_TEXT;
    it.pszText = text;
    it.cchTextMax = sizeof text;
    SendMessageA(d.hwndItem, TCM_GETITEMA, d.itemID, reinterpret_cast<LPARAM>(&it));
    RECT r = d.rcItem;
    // Chosen tab: the page's own colour, so it joins the page below.
    // Others: a darker grey, so they stand out as separate, clickable tabs.
    HBRUSH fill = chosen ? GetSysColorBrush(COLOR_BTNFACE) : CreateSolidBrush(RGB(212, 216, 224));
    FillRect(d.hDC, &r, fill);
    if (!chosen) {
        DeleteObject(fill);
        // Outline (top and sides), mid grey: clear edges between tabs.
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(150, 155, 165));
        HGDIOBJ op = SelectObject(d.hDC, pen);
        MoveToEx(d.hDC, r.left, r.bottom, nullptr);
        LineTo(d.hDC, r.left, r.top);
        LineTo(d.hDC, r.right - 1, r.top);
        LineTo(d.hDC, r.right - 1, r.bottom);
        SelectObject(d.hDC, op);
        DeleteObject(pen);
    }
    HGDIOBJ old = SelectObject(d.hDC, f);
    SetBkMode(d.hDC, TRANSPARENT);
    SetTextColor(d.hDC, chosen ? GetSysColor(COLOR_BTNTEXT) : RGB(60, 64, 72));
    DrawTextA(d.hDC, text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(d.hDC, old);
}

int nearest_choice(const Choice* c, int n, double v) {
    int best = 0;
    for (int i = 1; i < n; ++i)
        if (std::fabs(c[i].value - v) < std::fabs(c[best].value - v)) best = i;
    return best;
}

void fill_choices(HWND combo, const Choice* c, int n, double v) {
    SendMessageA(combo, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < n; ++i) SendMessageA(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(c[i].label));
    SendMessageA(combo, CB_SETCURSEL, nearest_choice(c, n, v), 0);
}

bool Page::create(HWND parent) {
    static bool registered = false;
    if (!registered) {
        WNDCLASSA wc{};
        wc.lpfnWndProc = proc;
        wc.hInstance = host_.ui->inst;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
        wc.lpszClassName = PAGE_CLASS;
        RegisterClassA(&wc);
        registered = true;
    }
    CreateWindowExA(WS_EX_CONTROLPARENT, PAGE_CLASS, "", WS_CHILD | WS_VSCROLL | WS_CLIPCHILDREN, 0, 0, 10, 10,
                    parent, nullptr, host_.ui->inst, this);
    if (!hwnd_) return false;
    build();
    return true;
}

int Page::group(const char* title, int y, int width, int body) {
    (void)body;   // plain headings: Wine paints group boxes white inside
    add("STATIC", title, SS_LEFT | SS_NOPREFIX, 12, y, width, 26, 0, host_.ui->bold);
    return y + 30;
}

void Page::rebuild(const std::function<void()>& change) {
    int keep = scroll_;
    scroll_to(0);
    change();
    update_scroll();
    scroll_to(keep);
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void Page::place(int x, int y, int w, int h) {
    MoveWindow(hwnd_, x, y, w, h, TRUE);
}

void Page::update_scroll() {
    SCROLLINFO si{};
    si.cbSize = sizeof si;
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    si.nMin = 0;
    si.nMax = std::max(content_h_ - 1, 0);
    si.nPage = UINT(view_h_);
    si.nPos = scroll_;
    SetScrollInfo(hwnd_, SB_VERT, &si, TRUE);
}

void Page::scroll_to(int pos) {
    pos = std::max(0, std::min(pos, content_h_ - view_h_));
    if (pos == scroll_) return;
    ScrollWindowEx(hwnd_, 0, scroll_ - pos, nullptr, nullptr, nullptr, nullptr,
                   SW_SCROLLCHILDREN | SW_INVALIDATE | SW_ERASE);
    scroll_ = pos;
    update_scroll();
}

// Read-only and disabled text boxes ask for their colours as labels do.
static bool is_text_box(HWND h) {
    char cls[8] = "";
    GetClassNameA(h, cls, sizeof cls);
    return lstrcmpiA(cls, "Edit") == 0;
}

LRESULT Page::handle(UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_COMMAND:
        command(LOWORD(w), HIWORD(w));
        return 0;
    case WM_SIZE: {
        view_h_ = HIWORD(l);
        int keep = scroll_;
        scroll_to(0);   // lay out from the top, then scroll back
        resized(LOWORD(l), view_h_);
        update_scroll();
        scroll_to(keep);
        return 0;
    }
    case WM_VSCROLL: {
        SCROLLINFO si{};
        si.cbSize = sizeof si;
        si.fMask = SIF_ALL;
        GetScrollInfo(hwnd_, SB_VERT, &si);
        int line = host_.ui->px(30), pos = scroll_;
        switch (LOWORD(w)) {
        case SB_LINEUP: pos -= line; break;
        case SB_LINEDOWN: pos += line; break;
        case SB_PAGEUP: pos -= view_h_; break;
        case SB_PAGEDOWN: pos += view_h_; break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION: pos = si.nTrackPos; break;
        case SB_TOP: pos = 0; break;
        case SB_BOTTOM: pos = content_h_; break;
        }
        scroll_to(pos);
        return 0;
    }
    case WM_MOUSEWHEEL:
        scroll_to(scroll_ - GET_WHEEL_DELTA_WPARAM(w) * host_.ui->px(90) / WHEEL_DELTA);
        return 0;
    case WM_CTLCOLORSTATIC:   // plain window background behind labels
        if (is_text_box(reinterpret_cast<HWND>(l))) {
            // Solid behind the text: a text box draws new text straight over
            // the old (the Log's lines ended up on top of each other).
            SetBkMode(reinterpret_cast<HDC>(w), OPAQUE);
            SetBkColor(reinterpret_cast<HDC>(w), GetSysColor(COLOR_BTNFACE));
            return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
        }
        SetBkMode(reinterpret_cast<HDC>(w), TRANSPARENT);
        if (is_link(reinterpret_cast<HWND>(l))) SetTextColor(reinterpret_cast<HDC>(w), RGB(0, 70, 200));
        return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
    case WM_SETCURSOR:
        if (is_link(reinterpret_cast<HWND>(w))) {
            SetCursor(LoadCursor(nullptr, IDC_HAND));
            return TRUE;
        }
        break;
    }
    return DefWindowProcA(hwnd_, m, w, l);
}

LRESULT CALLBACK Page::proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) {
        auto* self = static_cast<Page*>(reinterpret_cast<CREATESTRUCTA*>(l)->lpCreateParams);
        self->hwnd_ = h;
        SetWindowLongPtrA(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    auto* self = reinterpret_cast<Page*>(GetWindowLongPtrA(h, GWLP_USERDATA));
    return self ? self->handle(m, w, l) : DefWindowProcA(h, m, w, l);
}
