// The settings window frame (window.h): the header (mod name, the notice
// or the current problem, Launch game), the four tabs (win_slots.h,
// win_types.h, win_shots.h and the log), saving and passing on
// settings, locking while the game runs, installing the mod's game files
// while the window is open (modfiles.h), launching the game and, on
// Linux, stepping aside while Steam starts it (proton.h) and making way
// when the player goes to the game (giveway.h).
#include "window.h"
#include "focushelp.h"
#include "gamedir.h"
#include "gameproc.h"
#include "gamewatch.h"
#include "giveway.h"
#include "modfiles.h"
#include "proton.h"
#include "win_shots.h"
#include "win_slots.h"
#include "win_types.h"

#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace {
const char* CLASS_NAME = "RoadsideCameraModSettings";
const char* TITLE = "Roadside Camera Mod - Forza Horizon 6";
const char* CREDITS = "Roadside Camera Mod for Forza Horizon 6 by Minnty Labs";
const char* PROJECT_URL = "https://github.com/minntylabs/roadside-camera-mod";
const char* LAUNCH_URL = "steam://rungameid/2483190";
const UINT WM_INSTALL_DONE = WM_APP + 1, WM_GAME_LOOK = WM_APP + 2, WM_HANDOFF = WM_APP + 3;   // gamewatch.h, proton.h
const UINT_PTR TIMER_LOG = 1, TIMER_QUIT = 2, TIMER_REINSTALL = 3, TIMER_BLINK = 4, TIMER_FRONT = 5;
const int ID_LAUNCH = 100;
const char* NOTICE = "Mod is active. Close this window to deactivate it.";
const int PAD = 10;  // units
// The header above the tabs (units, from PAD down): the mod's name and,
// under it, the notice (or the current problem) on the left; Launch game
// on the right, on every tab.
const int TITLE_H = 30, NOTICE_H = 24, GAP = 6;
// The header band runs from the window's top edge to the tabs; the text
// and Launch game are each centred up and down in it.
const int HEADER_MARGIN = 22;   // above and below the two lines of text
const int BAND_H = TITLE_H + NOTICE_H + 2 * HEADER_MARGIN;
const int RULE_Y = BAND_H - 12;   // the line between the header and the tabs
const int LAUNCH_RAISE = 5;       // Launch game a little up, level with the text as it looks
const int HEADER_H = BAND_H - PAD;   // from PAD down to the tabs
const int LAUNCH_W = 220, LAUNCH_H = 46;
const int PAGE_W = 760 + 30;  // units: page content and its scroll bar

// "Log" tab: what the mod is doing, with the credits and the project's
// web page under it.
class LogPage : public Page {
public:
    using Page::Page;
    ~LogPage() override {
        if (link_font_) DeleteObject(link_font_);
    }
    void append(const std::vector<std::string>& lines) {
        if (GetWindowTextLengthA(log_) > 60000) SetWindowTextA(log_, "");
        std::string text;
        for (const std::string& l : lines) text += l + "\r\n";
        int end = GetWindowTextLengthA(log_);
        SendMessageA(log_, EM_SETSEL, end, end);
        SendMessageA(log_, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(text.c_str()));
    }

protected:
    void build() override {
        log_ = add("EDIT", "", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_BORDER, 0, 0, 100, 100);
        const DWORD centred = SS_CENTER | SS_NOPREFIX | SS_ENDELLIPSIS;
        credits_ = add("STATIC", CREDITS, centred, 0, 0, 100, LINE_H);
        LOGFONTA lf{};
        GetObjectA(host_.ui->font, sizeof lf, &lf);
        lf.lfUnderline = TRUE;
        link_font_ = CreateFontIndirectA(&lf);
        link_ = add("STATIC", PROJECT_URL + 8 /* without https:// */, centred | SS_NOTIFY, 0, 0, 100, LINE_H, ID_LINK,
                    link_font_);
    }
    void resized(int w, int h) override {
        int p = host_.ui->px(PAD), line = host_.ui->px(LINE_H), cw = std::max(w - 2 * p, 10);
        int log_h = std::max(h - 2 * p - host_.ui->px(GAP) - 2 * line, 10);
        MoveWindow(log_, p, p, cw, log_h, TRUE);
        MoveWindow(credits_, p, p + log_h + host_.ui->px(GAP), cw, line, TRUE);
        // Only the address itself is clickable.
        HDC dc = GetDC(link_);
        HGDIOBJ old = SelectObject(dc, link_font_);
        SIZE text{};
        GetTextExtentPoint32A(dc, PROJECT_URL + 8, int(strlen(PROJECT_URL + 8)), &text);
        SelectObject(dc, old);
        ReleaseDC(link_, dc);
        int lw = std::min<int>(text.cx + host_.ui->px(4), cw);
        MoveWindow(link_, p + (cw - lw) / 2, p + log_h + host_.ui->px(GAP) + line, lw, line, TRUE);
    }
    bool is_link(HWND label) const override { return label == link_; }
    void command(int id, int code) override {
        if (id == ID_LINK && code == STN_CLICKED)
            ShellExecuteA(hwnd_, "open", PROJECT_URL, nullptr, nullptr, SW_SHOWNORMAL);
    }

private:
    static const int LINE_H = 24, ID_LINK = 1;   // units
    HWND log_ = nullptr, credits_ = nullptr, link_ = nullptr;
    HFONT link_font_ = nullptr;
};

class SettingsWindow {
public:
    explicit SettingsWindow(const WindowSetup& s) : setup_(s), set_(s.settings) {}
    int run(HINSTANCE inst);

private:
    enum class After { Nothing, Launch, Retry };   // Retry: the player pressed Install mod
    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l);
    LRESULT handle(UINT m, WPARAM w, LPARAM l);
    void build();
    void layout();
    void show_tab(int i);
    void changed();
    void drain_log();
    void set_game_running(bool running);
    void refresh_install();
    void set_problem(const std::string& p);
    void show_notice();
    void blink_notice();
    void update_button();
    void want_install();
    void start_install(After after);
    void locate_game();
    void install_done(bool ok);
    void ask_steam();   // to start the game
    void handoff_done(const HandoffAnswer& a);
    static DWORD WINAPI install_thread(LPVOID self);
    void remove_files();
    void step_aside();
    void look_at_front();
    void note_state(UINT m, WPARAM w);

    WindowSetup setup_;
    Settings set_;
    Ui ui_;
    PageHost host_;
    std::unique_ptr<SlotsPage> slots_page_;
    std::unique_ptr<TypesPage> types_page_;
    std::unique_ptr<ShotsPage> shots_page_;
    std::unique_ptr<LogPage> log_page_;
    std::vector<Page*> pages_;
    HWND hwnd_ = nullptr, title_ = nullptr, notice_ = nullptr, launch_ = nullptr, rule_ = nullptr, tabs_ = nullptr;
    std::string problem_;   // why Launch game or settings are unavailable (notice line + Log)

    InstallState state_;
    SlotNames install_names_;   // what the install thread writes
    SlotNames installed_names_; // written by the last install from this window
    bool names_known_ = false;  // installed_names_ is what the game folder has
    bool failed_ = false;       // the last install failed: no retry until something changes
    // The button says Install mod (after a failed install) or Locate game
    // (game folder not found), not Launch game.
    bool offer_install_ = false, offer_locate_ = false;
    bool checked_ = false, game_running_ = false, busy_ = false, close_after_ = false;
    After after_ = After::Nothing;
    GameWatch game_watch_;
    DWORD game_pid_ = 0;
    const bool wine_ = under_proton();
    GiveWay give_way_{wine_};
    FocusHelp focus_help_;
    bool minimized_ = false;      // for the log
    std::string handoff_error_;   // Linux: could not step aside for the game
    bool stepping_aside_ = false; // Linux: waiting for the answer to that
};

void SettingsWindow::build() {
    host_.ui = &ui_;
    host_.set = &set_;
    host_.changed = [this] { changed(); };
    const DWORD centred = SS_CENTER | SS_NOPREFIX | SS_ENDELLIPSIS;
    title_ = ui_.add(hwnd_, "STATIC", TITLE, centred, PAD, PAD, 100, TITLE_H, 0, ui_.title);
    notice_ = ui_.add(hwnd_, "STATIC", NOTICE, centred, PAD, PAD, 100, NOTICE_H);
    rule_ = ui_.add(hwnd_, "STATIC", "", SS_ETCHEDHORZ, PAD, RULE_Y, 100, 2);
    // Owner-drawn tabs: shaded and outlined so they read as clickable tabs.
    tabs_ = ui_.add(hwnd_, WC_TABCONTROLA, "", WS_CLIPSIBLINGS | WS_TABSTOP | TCS_OWNERDRAWFIXED, PAD, PAD + HEADER_H,
                    100, 100, 0, ui_.tab);
    launch_ = ui_.add(hwnd_, "BUTTON", "Launch game", BS_OWNERDRAW | WS_TABSTOP, PAD, PAD, LAUNCH_W, LAUNCH_H, ID_LAUNCH,
                      ui_.big);
    // Room either side of each tab's label (and a little above / below).
    SendMessageA(tabs_, TCM_SETPADDING, 0, MAKELPARAM(ui_.px(16), ui_.px(5)));
    const char* names[] = {"Replay camera slots", "Customize Cameras", "Custom Shots", "Log"};
    for (int i = 0; i < 4; ++i) {
        TCITEMA it{};
        it.mask = TCIF_TEXT;
        it.pszText = const_cast<char*>(names[i]);
        SendMessageA(tabs_, TCM_INSERTITEMA, i, reinterpret_cast<LPARAM>(&it));
    }
    slots_page_ = std::make_unique<SlotsPage>(host_);
    types_page_ = std::make_unique<TypesPage>(host_, [this] { slots_page_->refresh(); });
    shots_page_ = std::make_unique<ShotsPage>(host_, [this] { types_page_->refresh(); });
    log_page_ = std::make_unique<LogPage>(host_);
    pages_ = {slots_page_.get(), types_page_.get(), shots_page_.get(), log_page_.get()};
    for (Page* p : pages_) p->create(hwnd_);

    // Size: everything visible if the screen allows, never larger than
    // the screen's usable area (the pages scroll then).
    int content = 0;
    for (Page* p : pages_) content = std::max(content, p->content_height());
    RECT tab{0, 0, ui_.px(PAGE_W), content};
    SendMessageA(tabs_, TCM_ADJUSTRECT, TRUE, reinterpret_cast<LPARAM>(&tab));
    RECT rc{0, 0, tab.right - tab.left + ui_.px(2 * PAD), tab.bottom - tab.top + ui_.px(HEADER_H + 2 * PAD)};
    DWORD ws = DWORD(GetWindowLongPtrA(hwnd_, GWL_STYLE));
    AdjustWindowRect(&rc, ws, FALSE);
    RECT work;
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
    int w = std::min<int>(rc.right - rc.left, work.right - work.left);
    int h = std::min<int>(rc.bottom - rc.top, work.bottom - work.top);
    SetWindowPos(hwnd_, nullptr, work.left + (work.right - work.left - w) / 2, work.top + (work.bottom - work.top - h) / 2,
                 w, h, SWP_NOZORDER);
    layout();
    show_tab(std::max(0, std::min<int>(setup_.start_tab, int(pages_.size()) - 1)));
    set_game_running(game_running());   // the first look: decides whether to install now
}

void SettingsWindow::layout() {
    RECT rc;
    GetClientRect(hwnd_, &rc);
    int p = ui_.px(PAD), top = ui_.px(PAD + HEADER_H), w = std::max<int>(rc.right - 2 * p, 10);
    // Header: Launch game at the right; the two lines of text centred left to
    // right in the space beside it. Both centred up and down in the band.
    int lw = ui_.px(LAUNCH_W), lx = p + w - lw - ui_.px(PAD), tw = std::max<int>(lx - 2 * p, 10);
    int ty = (ui_.px(BAND_H) - ui_.px(TITLE_H + NOTICE_H)) / 2;
    MoveWindow(title_, p, ty, tw, ui_.px(TITLE_H), TRUE);
    MoveWindow(notice_, p, ty + ui_.px(TITLE_H), tw, ui_.px(NOTICE_H), TRUE);
    int lh = ui_.px(LAUNCH_H);
    MoveWindow(launch_, lx, (ui_.px(BAND_H) - lh) / 2 - ui_.px(LAUNCH_RAISE), lw, lh, TRUE);
    MoveWindow(rule_, p, ui_.px(RULE_Y), w, 2, TRUE);
    RECT tab{p, top, std::max<int>(rc.right - p, p + 10), std::max<int>(rc.bottom - p, top + 10)};
    MoveWindow(tabs_, tab.left, tab.top, tab.right - tab.left, tab.bottom - tab.top, TRUE);
    // Pages sit on top of the tab control's display area.
    RECT area{0, 0, tab.right - tab.left, tab.bottom - tab.top};
    SendMessageA(tabs_, TCM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>(&area));
    int x = tab.left + area.left, y = tab.top + area.top, aw = area.right - area.left, ah = area.bottom - area.top;
    for (Page* pg : pages_) pg->place(x, y, aw, std::max(ah, 10));
}

void SettingsWindow::show_tab(int i) {
    SendMessageA(tabs_, TCM_SETCURSEL, i, 0);
    for (size_t k = 0; k < pages_.size(); ++k) pages_[k]->show(int(k) == i);
}

// Slots or camera types changed: save them and hand them to the camera
// thread. New slot names reach the game by installing again (soon).
void SettingsWindow::changed() {
    setup_.engine->set_settings(set_);
    if (!set_.cams.save(setup_.cams_ini)) setup_.log->say("could not save the camera slots to " + setup_.cams_ini);
    failed_ = false;
    SetTimer(hwnd_, TIMER_REINSTALL, 1500, nullptr);
}

// Install if the game folder lacks the files for the current slots and
// the game is closed (it reads them only at start). Called when the
// window opens, when the game closes and after changes.
void SettingsWindow::want_install() {
    if (busy_ || failed_ || game_running_ || state_.game.empty()) return;
    if (state_.installed && names_known_ && installed_names_ == set_.cams.names()) return;
    start_install(After::Nothing);
}

void SettingsWindow::drain_log() {
    std::vector<std::string> lines = setup_.log->take();
    if (lines.empty()) return;
    log_page_->append(lines);
}

// A new problem (or none): shown in place of the notice under the title and
// written to the Log once.
void SettingsWindow::set_problem(const std::string& p) {
    if (p == problem_) return;
    problem_ = p;
    show_notice();
    if (!p.empty() && !busy_) setup_.log->say(p);   // the installer reports its own progress
}

void SettingsWindow::show_notice() {
    KillTimer(hwnd_, TIMER_BLINK);
    SetWindowTextA(notice_, problem_.empty() ? NOTICE : problem_.c_str());
}

// Blank for a moment, then back: a retry that fails at once would
// otherwise look as if the button did nothing.
void SettingsWindow::blink_notice() {
    SetWindowTextA(notice_, "");
    SetTimer(hwnd_, TIMER_BLINK, 300, nullptr);
}

// Locate game if it was not found, Install mod after a failed install,
// else Launch game. The text stays
// while an install runs.
void SettingsWindow::update_button() {
    bool offer = busy_ ? offer_install_ : failed_ && !game_running_;
    const bool locate = state_.game.empty();
    if (offer != offer_install_ || locate != offer_locate_) {
        offer_install_ = offer, offer_locate_ = locate;
        SetWindowTextA(launch_, locate ? "Locate game" : offer ? "Install mod" : "Launch game");
        InvalidateRect(launch_, nullptr, TRUE);
    }
    EnableWindow(launch_, !busy_ && (locate || !game_running_));
}

// The game reads the slots and their names only at start: the slots tab
// locks while it runs (the other tabs apply changes live).
void SettingsWindow::set_game_running(bool running) {
    if (running == game_running_ && checked_) return;
    checked_ = true;
    game_running_ = running;
    for (Page* p : pages_) p->set_game_running(running);
    refresh_install();
    if (!running) failed_ = false;
    want_install();
}

void SettingsWindow::refresh_install() {
    state_ = setup_.files->state();
    set_problem(
        state_.game.empty() ? "Game not found. Click Locate game and choose forzahorizon6.exe."
        : busy_             ? "Installing the mod's files in the game..."
        : game_running_ && !state_.installed
            ? "The game was started first: close it and start it again, keeping this window open."
        : !handoff_error_.empty() ? "Could not step aside for the game (" + handoff_error_ + "): close this window."
        : failed_       ? "Could not install the mod's files (see the Log tab)."
                        : "");
    update_button();
}

// The player shows where the game is; kept for the next start (gamedir.h).
void SettingsWindow::locate_game() {
    char path[MAX_PATH] = "";
    OPENFILENAMEA ofn{};
    ofn.lStructSize = sizeof ofn;
    ofn.hwndOwner = hwnd_;
    ofn.lpstrFilter = "forzahorizon6.exe\0forzahorizon6.exe\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = sizeof path;
    ofn.lpstrTitle = "Locate game: choose forzahorizon6.exe";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    while (GetOpenFileNameA(&ofn)) {
        std::string dir = path;
        dir.erase(std::min(dir.find_last_of("\\/"), dir.size()));
        if (!is_game_folder(dir)) {
            MessageBoxA(hwnd_, "That is not the game. Choose forzahorizon6.exe.", "Locate game", MB_OK | MB_ICONWARNING);
            path[0] = 0;
            continue;
        }
        if (save_game_folder(setup_.dir, dir)) {
            setup_.log->say("Game located: " + dir);
        } else {
            MessageBoxA(hwnd_, "Could not save the game's location in the mod's folder.", "Locate game", MB_OK | MB_ICONWARNING);
        }
        break;
    }
    refresh_install();
    want_install();
}

DWORD WINAPI SettingsWindow::install_thread(LPVOID p) {
    auto* self = static_cast<SettingsWindow*>(p);
    Report say = [self](const std::string& m) { self->setup_.log->say(m); };
    bool ok = self->setup_.files->install(self->install_names_, say);
    PostMessageA(self->hwnd_, WM_INSTALL_DONE, ok, 0);
    return 0;
}

void SettingsWindow::start_install(After after) {
    KillTimer(hwnd_, TIMER_REINSTALL);
    if (busy_ || stepping_aside_ || state_.game.empty()) return;
    if (game_running()) {
        setup_.log->say("The game is running: the mod's files change only while it is closed.");
        return;
    }
    busy_ = true, after_ = after;
    install_names_ = set_.cams.names();
    refresh_install();
    HANDLE t = CreateThread(nullptr, 0, install_thread, this, 0, nullptr);
    if (t) CloseHandle(t);
    else busy_ = false, refresh_install();
}

void SettingsWindow::ask_steam() {
    const bool asked =
        wine_ ? request_handoff(hwnd_, WM_HANDOFF, Handoff::StartGame, setup_.dir)
              : reinterpret_cast<INT_PTR>(ShellExecuteA(hwnd_, "open", LAUNCH_URL, nullptr, nullptr, SW_SHOWNORMAL)) > 32;
    if (!asked) setup_.log->say("Could not start Steam: start the game yourself.");
}

void SettingsWindow::install_done(bool ok) {
    busy_ = false;
    failed_ = !ok;
    if (ok) installed_names_ = install_names_, names_known_ = true, setup_.log->say("Installed.");
    drain_log();
    refresh_install();
    if (close_after_) {   // the window was closed during the install
        DestroyWindow(hwnd_);
        return;
    }
    if (after_ == After::Launch && ok) {
        setup_.log->say("Starting the game through Steam. Keep this window open while you play.");
        ask_steam();
    }
    if (after_ == After::Retry && !ok) blink_notice();
    after_ = After::Nothing;
}

// The program is ending: take the mod's files out of the game (once).
void SettingsWindow::remove_files() {
    KillTimer(hwnd_, TIMER_REINSTALL);
    setup_.files->remove_at_exit([this](const std::string& m) { setup_.log->say(m); });
}

// Linux: Proton starts the game only once this program has ended. When
// Steam starts it, close with the files left in place; reopen_linux.sh opens
// the window again once the game runs (proton.h).
void SettingsWindow::step_aside() {
    if (busy_ || stepping_aside_ || !handoff_error_.empty()) return;
    stepping_aside_ = request_handoff(hwnd_, WM_HANDOFF, Handoff::Reopen, setup_.dir);
    if (!stepping_aside_) handoff_error_ = "could not start a thread", refresh_install();
}

// Linux: what came of ask_steam or step_aside.
void SettingsWindow::handoff_done(const HandoffAnswer& a) {
    if (a.what == Handoff::StartGame) {
        if (a.ok) return;
        setup_.log->say(a.answered ? "Could not start Steam: start the game yourself."
                                   : "If Steam does not open, start the game yourself.");
        setup_.log->say("(" + a.why + ")");
        return;
    }
    stepping_aside_ = false;
    if (!a.ok) {
        handoff_error_ = a.why;
        refresh_install();
        if (close_after_) DestroyWindow(hwnd_);
        return;
    }
    setup_.log->say("Steam is starting the game: this window closes and reopens when the game is running.");
    setup_.files->keep_at_exit();
    DestroyWindow(hwnd_);
}

// Linux: minimise this window when the player has gone to the game and it
// lies over or under the game's picture. None of these calls waits for the
// game's window, and the game keeps the keyboard.
void SettingsWindow::look_at_front() {
    focus_help_.beat(game_pid_);
    const HWND front = GetForegroundWindow();
    DWORD pid = 0;
    if (front) GetWindowThreadProcessId(front, &pid);
    RECT mod{}, game{}, both{};
    FrontLook l;
    l.mod_in_front = pid == GetCurrentProcessId();
    l.game_in_front = pid && pid == game_pid_;
    l.minimized = IsIconic(hwnd_);
    l.dialog = !IsWindowEnabled(hwnd_);   // a message box locks the window under it
    l.overlap = l.game_in_front && GetWindowRect(hwnd_, &mod) && GetWindowRect(front, &game) &&
                IntersectRect(&both, &mod, &game);
    if (!give_way_.look(l, GetTickCount64())) return;
    char line[200];
    std::snprintf(line, sizeof line, "window: minimised, the game is in front (mod %ldx%ld at %ld,%ld, game %ldx%ld at %ld,%ld)",
                  mod.right - mod.left, mod.bottom - mod.top, mod.left, mod.top, game.right - game.left,
                  game.bottom - game.top, game.left, game.top);
    setup_.log->detail(line);
    ShowWindow(hwnd_, SW_SHOWMINNOACTIVE);
}

// Linux: when the window gets and loses the keyboard and comes back, for
// the log file (clicks and freezes there depend on it).
void SettingsWindow::note_state(UINT m, WPARAM w) {
    if (m == WM_ACTIVATE) {
        setup_.log->detail(LOWORD(w) == WA_INACTIVE ? "window: no longer active" : "window: activated");
    } else if ((w == SIZE_MINIMIZED) != minimized_) {
        minimized_ = !minimized_;
        if (!minimized_) setup_.log->detail("window: brought back");
    }
}

LRESULT SettingsWindow::handle(UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_COMMAND:
        if (LOWORD(w) == ID_LAUNCH && HIWORD(w) == BN_CLICKED) {
            if (offer_locate_) locate_game();
            else start_install(offer_install_ ? After::Retry : After::Launch);
        }
        return 0;
    case WM_DRAWITEM: {
        const auto& d = *reinterpret_cast<DRAWITEMSTRUCT*>(l);
        if (d.hwndItem == tabs_) draw_tab(d, ui_.tab);
        else draw_push_button(d, ui_.big);   // Launch game: its large text fits when greyed out under Wine
        return TRUE;
    }
    case WM_NOTIFY:
        if (reinterpret_cast<NMHDR*>(l)->hwndFrom == tabs_ && reinterpret_cast<NMHDR*>(l)->code == TCN_SELCHANGE)
            show_tab(int(SendMessageA(tabs_, TCM_GETCURSEL, 0, 0)));
        return 0;
    case WM_ACTIVATE:
        if (wine_) note_state(m, w);
        break;   // Windows does the rest
    case WM_SIZE:
        if (wine_) note_state(m, w);
        if (tabs_) {
            layout();
            // Maximise / restore: Wine leaves stale pixels (a second copy of
            // the title) and blank pages unless everything is repainted.
            RedrawWindow(hwnd_, nullptr, nullptr, RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN);
        }
        return 0;
    case WM_GETMINMAXINFO: {
        auto* mm = reinterpret_cast<MINMAXINFO*>(l);
        mm->ptMinTrackSize.x = ui_.px(420), mm->ptMinTrackSize.y = ui_.px(300);
        return 0;
    }
    case WM_TIMER:
        if (w == TIMER_LOG) drain_log();
        else if (w == TIMER_FRONT) look_at_front();
        else if (w == TIMER_REINSTALL) want_install();
        else if (w == TIMER_BLINK) show_notice();
        else if (w == TIMER_QUIT) DestroyWindow(hwnd_);
        return 0;
    case WM_GAME_LOOK:
        game_pid_ = DWORD(w);
        set_game_running(w != 0);
        if (l) step_aside();
        return 0;
    case WM_HANDOFF:
        handoff_done(*std::unique_ptr<HandoffAnswer>(reinterpret_cast<HandoffAnswer*>(l)));
        return 0;
    case WM_INSTALL_DONE:
        install_done(w != 0);
        return 0;
    case WM_CTLCOLORSTATIC:   // plain window background behind labels
        SetBkMode(reinterpret_cast<HDC>(w), TRANSPARENT);
        return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
    case WM_CLOSE:
        if (busy_ || stepping_aside_) close_after_ = true;   // let that finish first
        else DestroyWindow(hwnd_);
        return 0;
    case WM_QUERYENDSESSION:   // Windows logs off / shuts down: fine
        return TRUE;
    case WM_ENDSESSION:        // ... and may end the program after this
        if (w) remove_files(), setup_.log->flush();
        return 0;
    case WM_DESTROY:
        remove_files();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd_, m, w, l);
}

LRESULT CALLBACK SettingsWindow::proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) {
        auto* self = static_cast<SettingsWindow*>(reinterpret_cast<CREATESTRUCTA*>(l)->lpCreateParams);
        self->hwnd_ = h;
        SetWindowLongPtrA(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    auto* self = reinterpret_cast<SettingsWindow*>(GetWindowLongPtrA(h, GWLP_USERDATA));
    return self ? self->handle(m, w, l) : DefWindowProcA(h, m, w, l);
}

int SettingsWindow::run(HINSTANCE inst) {
    SetProcessDPIAware();   // sharp text at any display scaling; the layout scales itself
    INITCOMMONCONTROLSEX icc{sizeof icc, ICC_TAB_CLASSES | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
    ui_.init(inst);
    WNDCLASSA wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconA(inst, MAKEINTRESOURCEA(1));   // roadside.rc
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    wc.lpszClassName = CLASS_NAME;
    RegisterClassA(&wc);
    CreateWindowExA(WS_EX_CONTROLPARENT, CLASS_NAME, TITLE, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT,
                    CW_USEDEFAULT, 600, 600, nullptr, nullptr, inst, this);
    if (!hwnd_) return 1;
    build();
    // Reopened as the game starts (Linux): stay out of the game's way.
    ShowWindow(hwnd_, setup_.start_minimized ? SW_SHOWMINNOACTIVE : SW_SHOWNORMAL);
    SetTimer(hwnd_, TIMER_LOG, 250, nullptr);
    if (wine_) {
        SetTimer(hwnd_, TIMER_FRONT, 100, nullptr);
        focus_help_.start(hwnd_, [log = setup_.log](const std::string& m) { log->detail(m); });
    }
    if (!game_watch_.start(hwnd_, WM_GAME_LOOK)) setup_.log->say("could not watch for the game: reopen this window");
    if (setup_.quit_after > 0) SetTimer(hwnd_, TIMER_QUIT, UINT(setup_.quit_after * 1000), nullptr);
    MSG msg;
    while (GetMessageA(&msg, nullptr, 0, 0) > 0) {
        if (IsDialogMessageA(hwnd_, &msg)) continue;   // Tab between controls
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    game_watch_.stop();
    focus_help_.stop();
    ui_.free();
    return 0;
}
}  // namespace

int run_window(HINSTANCE inst, const WindowSetup& setup) {
    SettingsWindow w(setup);
    return w.run(inst);
}
