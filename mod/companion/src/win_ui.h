// Building blocks of the settings window (window.h): fonts and sizes that
// follow Windows display scaling, and Page, a tab's scrolling area.
#pragma once
#include "settings.h"
#include <windows.h>
#include <functional>
#include <string>

// Fonts and the scale of the layout. Layouts are written in "units" (one
// unit = one pixel at 100% display scaling with the normal text size);
// px() turns them into pixels on this screen.
struct Ui {
    HINSTANCE inst = nullptr;
    HFONT font = nullptr, bold = nullptr;
    HFONT title = nullptr;   // the mod's name at the top (larger, bold)
    HFONT big = nullptr;     // Launch game (larger, bold)
    HFONT tab = nullptr;     // tab labels (slightly larger)
    int dpi = 96;

    void init(HINSTANCE i);   // reads the screen's scaling, makes the fonts
    void free();
    int px(int units) const { return MulDiv(units, dpi, 96); }
    // A child control at (x, y, w, h) units.
    HWND add(HWND parent, const char* cls, const char* text, DWORD style, int x, int y, int w, int h,
             int id = 0, HFONT f = nullptr) const;
};

// Draws an owner-drawn (BS_OWNERDRAW) push button with text in font `f`:
// Wine cuts large text short on greyed-out normal buttons.
void draw_push_button(const DRAWITEMSTRUCT& d, HFONT f);
// Draws one tab of an owner-drawn (TCS_OWNERDRAWFIXED) tab control: the
// chosen tab light with bold-looking dark text, the others shaded darker,
// each outlined.
void draw_tab(const DRAWITEMSTRUCT& d, HFONT f);

// One drop-down choice: what the player reads and the number behind it.
struct Choice {
    const char* label;
    double value;
};
// Fills `combo` with `n` choices and selects the one nearest to `v`.
void fill_choices(HWND combo, const Choice* c, int n, double v);
// Index of the choice nearest to `v`.
int nearest_choice(const Choice* c, int n, double v);

// What the pages share with the window around them.
struct PageHost {
    Ui* ui = nullptr;
    Settings* set = nullptr;
    // A setting changed (already in *set): save it and pass it on.
    std::function<void()> changed;
};

// A tab's page: a child window whose controls scroll up and down when the
// window is too low to show them all.
class Page {
public:
    explicit Page(PageHost& host) : host_(host) {}
    virtual ~Page() = default;
    Page(const Page&) = delete;
    Page& operator=(const Page&) = delete;

    // Makes the page window (hidden) inside `parent`.
    bool create(HWND parent);
    HWND hwnd() const { return hwnd_; }
    void show(bool on) { ShowWindow(hwnd_, on ? SW_SHOW : SW_HIDE); }
    void place(int x, int y, int w, int h);   // pixels, in the parent
    int content_height() const { return content_h_; }   // pixels

    // The settings changed elsewhere: show them again.
    virtual void refresh() {}
    // The game started or closed. It reads the slots and their names only
    // when it starts; everything else the mod applies live.
    virtual void set_game_running(bool running) { (void)running; }

protected:
    virtual void build() = 0;   // add controls; set content_h_ (pixels)
    virtual void command(int id, int code) { (void)id, (void)code; }
    virtual void resized(int w, int h) { (void)w, (void)h; }
    // Is this label a web link (link colour, hand pointer)? Clicks on it
    // (labels made with SS_NOTIFY) arrive in command() as STN_CLICKED.
    virtual bool is_link(HWND label) const { (void)label; return false; }
    HWND add(const char* cls, const char* text, DWORD style, int x, int y, int w, int h, int id = 0,
             HFONT f = nullptr) {
        return host_.ui->add(hwnd_, cls, text, style, x, y, w, h, id, f);
    }
    // Adds or removes controls after build(): runs `change` with the page
    // scrolled to the top (so add() positions are right), then scrolls back.
    // Set content_h_ inside `change` if the content height changes.
    void rebuild(const std::function<void()>& change);
    // A section heading at y (units) above `body` units of controls;
    // returns the y of its first row.
    int group(const char* title, int y, int width, int body);

    PageHost& host_;
    HWND hwnd_ = nullptr;
    int content_h_ = 0;

private:
    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l);
    LRESULT handle(UINT m, WPARAM w, LPARAM l);
    void scroll_to(int pos);
    void update_scroll();
    int scroll_ = 0, view_h_ = 0;
};
