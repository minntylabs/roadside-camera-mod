#include "win_slots.h"

namespace {
enum Id { ID_SLOT = 200 };
const int W = 760;              // page content width (units)
// Rows in the first column (the rest go in the second): enough to fill
// the page, whose height is set by the tallest of the other tabs.
const int ROWS = 12;
const int ROW_H = 34;
// Extra space above the rows, so they sit centred in the page below the
// line of text (the page's height is set by the tallest other tab).
const int ROWS_DROP = 26;
// The second column's labels are short: start them further right, nearer
// their drop-downs.
const int COL2_NUDGE = 40;
const char* GAME_OWN = "Game's own camera";
}  // namespace

void SlotsPage::build() {
    // No heading: the tab's label already says "Replay camera slots".
    int r = 14;
    add("STATIC", "What each camera in the game's replay camera menu shows:", SS_LEFT, 20, r, W - 56, 24);
    note_ = add("STATIC", "", SS_LEFT | SS_NOPREFIX, 20, r + 30, W - 56, 24);
    r += 30 + ROWS_DROP;
    for (int s = 0; s < SLOT_COUNT; ++s) {
        int col = s / ROWS, row = s % ROWS;
        int x = 20 + col * (W - 20) / 2;
        std::string label = std::to_string(s + 1) + ". " + slot_game_name(s);
        int nudge = col == 0 ? 0 : COL2_NUDGE;
        add("STATIC", label.c_str(), SS_LEFT | SS_NOPREFIX, x + nudge, r + row * ROW_H + 4, 168 - nudge, 24);
        combo_[s] = add("COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, x + 170, r + row * ROW_H, 216,
                        300, ID_SLOT + s);
        SendMessageA(combo_[s], CB_SETDROPPEDWIDTH, host_.ui->px(230), 0);
    }
    int y = r + ROWS * ROW_H + 14;
    content_h_ = host_.ui->px(y);
    refresh();
}

void SlotsPage::fill_slot(int s) {
    HWND c = combo_[s];
    SendMessageA(c, CB_RESETCONTENT, 0, 0);
    SendMessageA(c, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(GAME_OWN));
    int sel = 0, i = 1;
    for (const CameraType* t : host_.set->cams.all()) {
        SendMessageA(c, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(t->name.c_str()));
        if (t->name == host_.set->cams.slot[s]) sel = i;
        ++i;
    }
    SendMessageA(c, CB_SETCURSEL, sel, 0);
}

void SlotsPage::refresh() {
    for (int s = 0; s < SLOT_COUNT; ++s) fill_slot(s);
}

// The game reads the slots and their names only when it starts.
void SlotsPage::set_game_running(bool running) {
    for (HWND c : combo_) EnableWindow(c, !running);
    SetWindowTextA(note_, running ? "The game is running: close the game to change the slots. "
                                    "(It reads them only when it starts.)"
                                  : "");
}

void SlotsPage::command(int id, int code) {
    Settings& set = *host_.set;
    if (id >= ID_SLOT && id < ID_SLOT + SLOT_COUNT && code == CBN_SELCHANGE) {
        int s = id - ID_SLOT;
        LRESULT i = SendMessageA(combo_[s], CB_GETCURSEL, 0, 0);
        auto types = set.cams.all();
        set.cams.slot[s] = i >= 1 && size_t(i) <= types.size() ? types[i - 1]->name : "";
        host_.changed();
    }
}
