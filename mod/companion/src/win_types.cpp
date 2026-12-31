#include "win_types.h"
#include <algorithm>

namespace {
enum Id { ID_LIST = 100, ID_NEW, ID_COPY, ID_DELETE, ID_NAME, ID_RENAME, ID_ROW = 200, ID_SHOT = 300, ID_GAME_LEVEL = 400, ID_GAME_LENGTH, ID_GAME };
const int W = 760;   // page content width (units)
const int ROW_H = 32, TICK_H = 26;
const char* BUILTIN_MARK = "  (built in)";

const Choice OFTEN[] = {{"Never", 0}, {"Rarely", 1}, {"Sometimes", 2}, {"Often", 3}};
// Share of the viewing time (GAME_SHARE), in GameLevel order.
const Choice GAME_TIME[GAME_LEVELS] = {{"Never", GAME_NEVER}, {"Rarely (10%)", GAME_RARELY},
    {"Sometimes (25%)", GAME_SOMETIMES}, {"Often (50%)", GAME_OFTEN}, {"Mostly (75%)", GAME_MOSTLY}};
// How long each game camera shot lasts (GAME_SECS), in GameLength order.
const Choice GAME_SHOT[GAME_LENGTHS] = {{"Short (3-5 seconds)", GAME_SHORT}, {"Medium (5-8 seconds)", GAME_MEDIUM},
    {"Long (8-12 seconds)", GAME_LONG}, {"Very long (12-20 seconds)", GAME_VERY_LONG}};
// Layout (units): the type list on the left, the editor on the right with
// columns for the shot rows (label, how often).
const int LX = 24, LW = 276, RX = LX + LW + 20, RW = W - RX - 12;
const int LABEL_W = 210, COMBO_W = 150, LENGTH_W = 210;

// Lowest "Include game cameras" choice of a type.
int lowest_level(const CameraType& t) { return t.needs_game_cams ? GAME_RARELY : GAME_NEVER; }
}  // namespace

// One drop-down list: which number of the camera type it shows.
struct TypesPage::Field {
    double ShotMix::*value;
    const Choice* choices;
    int count;
};

namespace {
using Field = TypesPage::Field;

struct RowDef {
    const char* label;
    Field often;
};
// The built-in shot types (only "how often" can be set).
const RowDef ROWS[] = {
    {"Roadside", {&ShotMix::roadside, OFTEN, 4}},   {"Low", {&ShotMix::low, OFTEN, 4}},
    {"High", {&ShotMix::high, OFTEN, 4}},           {"Long lens", {&ShotMix::long_lens, OFTEN, 4}},
    {"Handheld", {&ShotMix::handheld, OFTEN, 4}},
};
const int ROW_COUNT = sizeof ROWS / sizeof ROWS[0];

std::string list_text(const CameraType& t) { return t.builtin ? t.name + BUILTIN_MARK : t.name; }
}  // namespace

void TypesPage::build() {
    int y = 12;
    add("STATIC", "Camera types", SS_LEFT, LX, y, LW, 24, 0, host_.ui->bold);
    list_ = add("LISTBOX", "", LBS_NOTIFY | WS_BORDER | WS_VSCROLL | WS_TABSTOP | LBS_NOINTEGRALHEIGHT, LX, y + 28,
                LW, 300, ID_LIST);
    int by = y + 28 + 308;
    const int BW = (LW - 12) / 3;
    new_ = add("BUTTON", "New", BS_PUSHBUTTON | WS_TABSTOP, LX, by, BW, 30, ID_NEW);
    copy_ = add("BUTTON", "Copy", BS_PUSHBUTTON | WS_TABSTOP, LX + BW + 6, by, BW, 30, ID_COPY);
    delete_ = add("BUTTON", "Delete", BS_PUSHBUTTON | WS_TABSTOP, LX + 2 * (BW + 6), by, BW, 30, ID_DELETE);
    add("STATIC", "Camera types will show up in the slots on the first tab, and can be selected during replays.",
        SS_LEFT, LX, by + 40, LW, 100);

    add("STATIC", "Name", SS_LEFT, RX, y + 4, 60, 24);
    name_ = add("EDIT", "", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, RX + 60, y, RW - 160, 28, ID_NAME);
    SendMessageA(name_, EM_LIMITTEXT, MAX_NAME, 0);
    rename_ = add("BUTTON", "Rename", BS_PUSHBUTTON | WS_TABSTOP, RX + RW - 92, y, 92, 28, ID_RENAME);
    y += 36;
    note_ = add("STATIC", "", SS_LEFT | SS_NOPREFIX, RX, y, RW, 42);   // up to two lines
    y += 44;
    const int CX = RX + LABEL_W;
    add("STATIC", "Built-in shot types", SS_LEFT, RX, y + 6, LABEL_W, 24, 0, host_.ui->bold);
    add("STATIC", "How often", SS_LEFT, CX, y + 6, COMBO_W, 24, 0, host_.ui->bold);
    y += 32;
    for (const RowDef& r : ROWS) {
        add("STATIC", r.label, SS_LEFT, RX + 12, y + 4, LABEL_W - 16, 24);
        add_combo(r.often, CX, y, COMBO_W, ID_ROW + int(fields_.size()));
        y += ROW_H;
    }
    shots_y_ = y;
    list_bottom_ = by + 112;
    build_lower_rows();
    fill_list(builtin_types().front().name);
}

void TypesPage::build_lower_rows() {
    for (HWND h : shot_rows_) DestroyWindow(h);
    shot_rows_.clear(), shot_combos_.clear(), shot_names_.clear();
    const CameraType* t = selected();
    for_builtin_ = t && t->builtin;
    build_game_rows((for_builtin_ ? shots_y_ : build_shot_rows(shots_y_)) + 10);
}

int TypesPage::build_shot_rows(int y) {
    const int CX = RX + LABEL_W;
    shot_rows_.push_back(add("STATIC", "Your shot types", SS_LEFT, RX, y + 10, RW, 24, 0, host_.ui->bold));
    y += 36;
    const auto& shots = host_.set->cams.shots;
    if (shots.empty()) {
        shot_rows_.push_back(add("STATIC", "None yet: make your own on the Custom Shots tab.", SS_LEFT | SS_NOPREFIX,
                                 RX + 12, y + 4, RW - 12, 24));
        y += ROW_H;
    }
    for (size_t k = 0; k < shots.size(); ++k) {
        shot_rows_.push_back(add("STATIC", shots[k].name.c_str(), SS_LEFT | SS_NOPREFIX | SS_ENDELLIPSIS, RX + 12, y + 4,
                                 LABEL_W - 16, 24));
        HWND c = add("COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, CX, y, COMBO_W, 200, ID_SHOT + int(k));
        shot_rows_.push_back(c);
        shot_combos_.push_back(c);
        shot_names_.push_back(shots[k].name);
        y += ROW_H;
    }
    return y;
}

// How much of the time the game's cameras show, how long each shot is, and a checkbox for each of them.
void TypesPage::build_game_rows(int y) {
    shot_rows_.push_back(add("STATIC", "Include game cameras", SS_LEFT, RX, y + 4, LABEL_W, 24, 0, host_.ui->bold));
    game_level_ = add("COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, RX + LABEL_W, y, COMBO_W + 20, 200,
                      ID_GAME_LEVEL);
    shot_rows_.push_back(game_level_);
    y += ROW_H + 4;
    length_label_ = add("STATIC", "Game camera shot length", SS_LEFT, RX, y + 4, LABEL_W, 24);
    shot_rows_.push_back(length_label_);
    game_length_ = add("COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, RX + LABEL_W, y, LENGTH_W, 200,
                       ID_GAME_LENGTH);
    shot_rows_.push_back(game_length_);
    y += ROW_H + 4;
    game_label_ = add("STATIC", "Game cameras to include:", SS_LEFT, RX, y, RW, 24);
    shot_rows_.push_back(game_label_);
    y += 26;
    const int rows = (SLOT_COUNT + 1) / 2, col_w = (RW - 12) / 2;
    game_ticks_.clear();
    for (int s = 0; s < SLOT_COUNT; ++s) {
        HWND c = add("BUTTON", slot_game_name(s), BS_AUTOCHECKBOX | WS_TABSTOP, RX + 12 + s / rows * col_w,
                     y + s % rows * TICK_H, col_w - 8, 24, ID_GAME + s);
        shot_rows_.push_back(c);
        game_ticks_.push_back(c);
    }
    content_h_ = host_.ui->px(std::max(y + rows * TICK_H, list_bottom_) + 12);
}

void TypesPage::add_combo(const Field& f, int x, int y, int w, int id) {
    fields_.push_back(&f);
    combos_.push_back(add("COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, x, y, w, 200, id));
}

void TypesPage::fill_list(const std::string& select) {
    filling_ = true;
    SendMessageA(list_, LB_RESETCONTENT, 0, 0);
    int sel = 0, i = 0;
    for (const CameraType* t : host_.set->cams.all()) {
        SendMessageA(list_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(list_text(*t).c_str()));
        if (t->name == select) sel = i;
        ++i;
    }
    SendMessageA(list_, LB_SETCURSEL, sel, 0);
    filling_ = false;
    show_selected();
}

void TypesPage::show_selected() {
    auto types = host_.set->cams.all();
    LRESULT i = SendMessageA(list_, LB_GETCURSEL, 0, 0);
    if (i < 0 || size_t(i) >= types.size()) return;
    const CameraType& t = *types[i];
    current_ = t.name;
    if (for_builtin_ != t.builtin) rebuild([this] { build_lower_rows(); });
    filling_ = true;
    SetWindowTextA(name_, t.name.c_str());
    for (size_t i = 0; i < fields_.size(); ++i)
        fill_choices(combos_[i], fields_[i]->choices, fields_[i]->count, t.mix.*(fields_[i]->value));
    for (size_t i = 0; i < shot_combos_.size(); ++i) fill_choices(shot_combos_[i], OFTEN, 4, t.often(shot_names_[i]));
    const int low = lowest_level(t);
    fill_choices(game_level_, GAME_TIME + low, GAME_LEVELS - low, t.game_level);
    fill_choices(game_length_, GAME_SHOT, GAME_LENGTHS, t.game_length);
    for (int s = 0; s < SLOT_COUNT; ++s)
        SendMessageA(game_ticks_[s], BM_SETCHECK, t.game_ticks[s] ? BST_CHECKED : BST_UNCHECKED, 0);
    filling_ = false;
    enable_editor();
}

CameraType* TypesPage::selected() { return host_.set->cams.find(current_); }

CameraType* TypesPage::selected_custom() {
    CameraType* t = selected();
    return t && !t->builtin ? t : nullptr;
}

void TypesPage::enable_editor() {
    bool own = selected_custom() != nullptr;
    // The game's menu shows the slots' type names, read when it starts:
    // a type in a slot keeps its name (and its slot) while the game runs.
    bool fixed = own && running_ && host_.set->cams.in_slot(current_);
    EnableWindow(name_, own && !fixed);
    EnableWindow(rename_, own && !fixed);
    for (HWND c : combos_) EnableWindow(c, own);
    for (HWND c : shot_combos_) EnableWindow(c, own);
    EnableWindow(delete_, own && !fixed);
    enable_game_rows();
    SetWindowTextA(note_, !own    ? "Only game cameras can be changed here: press Copy to change the rest."
                          : fixed ? "Camera type in use - close game to rename/delete."
                                  : "Changes apply at once, even in active replays.");
}

void TypesPage::refresh() {
    rebuild([this] { build_lower_rows(); });
    fill_list(current_);
}

void TypesPage::set_game_running(bool running) {
    running_ = running;
    enable_editor();
}

void TypesPage::add_type(bool copy) {
    SlotConfig& cams = host_.set->cams;
    const CameraType* base = copy ? cams.find(current_) : nullptr;
    CameraType t;
    if (base) t = *base;
    t.name = cams.unused_name(base ? base->name : "My camera type");
    t.builtin = t.needs_game_cams = false;
    cams.custom.push_back(t);
    host_.changed();
    types_changed_();
    fill_list(t.name);
    SetFocus(name_);
    SendMessageA(name_, EM_SETSEL, 0, -1);
}

void TypesPage::delete_type() {
    if (!selected_custom()) return;
    std::string msg = "Delete the camera type \"" + current_ + "\"?\nSlots showing it go back to the game's own camera.";
    if (MessageBoxA(GetAncestor(hwnd_, GA_ROOT), msg.c_str(), "Roadside Camera Mod", MB_OKCANCEL | MB_ICONQUESTION) !=
        IDOK)
        return;
    host_.set->cams.remove(current_);
    host_.changed();
    types_changed_();
    fill_list(builtin_types().front().name);
}

void TypesPage::apply_name() {
    if (!selected_custom()) return;
    char buf[64] = {};
    GetWindowTextA(name_, buf, sizeof buf);
    std::string name = buf;
    if (name == current_) return;
    std::string problem = SlotConfig::type_name_problem(name);
    if (problem.empty() && host_.set->cams.find(name)) problem = "There is already a camera type with that name.";
    if (!problem.empty()) {
        MessageBoxA(GetAncestor(hwnd_, GA_ROOT), problem.c_str(), "Roadside Camera Mod", MB_OK | MB_ICONINFORMATION);
        SetWindowTextA(name_, current_.c_str());
        return;
    }
    host_.set->cams.rename(current_, name);
    host_.changed();
    types_changed_();
    fill_list(name);
}

void TypesPage::apply_rows() {
    CameraType* t = selected_custom();
    if (!t) return;
    for (size_t c = 0; c < fields_.size(); ++c) {
        const Field& f = *fields_[c];
        LRESULT i = SendMessageA(combos_[c], CB_GETCURSEL, 0, 0);
        double& v = t->mix.*(f.value);
        // Keep hand-edited values (cameras.ini) the list can't show.
        if (i >= 0 && i < f.count && nearest_choice(f.choices, f.count, v) != i) v = f.choices[i].value;
    }
    for (size_t c = 0; c < shot_combos_.size(); ++c) {
        LRESULT i = SendMessageA(shot_combos_[c], CB_GETCURSEL, 0, 0);
        double v = t->often(shot_names_[c]);
        if (i >= 0 && i < 4 && nearest_choice(OFTEN, 4, v) != i) t->set_often(shot_names_[c], OFTEN[i].value);
    }
    host_.changed();
}

void TypesPage::apply_game_level() {
    CameraType* t = selected();
    LRESULT i = SendMessageA(game_level_, CB_GETCURSEL, 0, 0);
    if (!t || i < 0) return;
    t->game_level = int(i) + lowest_level(*t);
    host_.changed();
    enable_game_rows();
}

void TypesPage::apply_game_length() {
    CameraType* t = selected();
    LRESULT i = SendMessageA(game_length_, CB_GETCURSEL, 0, 0);
    if (!t || i < 0) return;
    t->game_length = int(i);
    host_.changed();
}

void TypesPage::apply_game_ticks() {
    CameraType* t = selected();
    if (!t) return;
    GameTicks ticks;
    for (int s = 0; s < SLOT_COUNT; ++s) ticks[s] = SendMessageA(game_ticks_[s], BM_GETCHECK, 0, 0) == BST_CHECKED;
    if (t->needs_game_cams && ticks == GameTicks{}) return show_selected();   // keeps the last one
    t->game_ticks = ticks;
    host_.changed();
    enable_game_rows();
}

// At Never the shot length and the ticks can be seen but not changed. The last tick of a type
// that needs game cameras can't be taken away.
void TypesPage::enable_game_rows() {
    const CameraType* t = selected();
    bool on = t && t->game_level != GAME_NEVER;
    // Moves the keyboard focus off a control before it is greyed out, so the keyboard keeps working.
    auto enable = [this](HWND control, bool can) {
        if (!can && GetFocus() == control) SetFocus(game_level_);
        EnableWindow(control, can);
    };
    EnableWindow(length_label_, on);
    enable(game_length_, on);
    EnableWindow(game_label_, on);
    bool last = t && t->needs_game_cams && std::count(t->game_ticks.begin(), t->game_ticks.end(), true) == 1;
    for (int s = 0; s < SLOT_COUNT; ++s) enable(game_ticks_[s], on && !(last && t->game_ticks[s]));
}

void TypesPage::command(int id, int code) {
    if (filling_) return;
    if (id == ID_LIST && code == LBN_SELCHANGE) show_selected();
    else if (id == ID_NEW && code == BN_CLICKED) add_type(false);
    else if (id == ID_COPY && code == BN_CLICKED) add_type(true);
    else if (id == ID_DELETE && code == BN_CLICKED) delete_type();
    else if (id == ID_RENAME && code == BN_CLICKED) apply_name();
    else if (id >= ID_ROW && id < ID_ROW + int(fields_.size()) && code == CBN_SELCHANGE) apply_rows();
    else if (id == ID_GAME_LEVEL && code == CBN_SELCHANGE) apply_game_level();
    else if (id == ID_GAME_LENGTH && code == CBN_SELCHANGE) apply_game_length();
    else if (id >= ID_GAME && id < ID_GAME + SLOT_COUNT && code == BN_CLICKED) apply_game_ticks();
    else if (id >= ID_SHOT && id < ID_SHOT + int(shot_combos_.size()) && code == CBN_SELCHANGE) apply_rows();
}
