#include "win_shots.h"
#include <algorithm>

namespace {
enum Id { ID_LIST = 100, ID_NEW, ID_COPY, ID_DELETE, ID_NAME, ID_RENAME, ID_COMBO = 200, ID_HEIGHT = 300 };
const int W = 760;   // page content width (units)
const int ROW_H = 32;
// Layout (units): the shot type list on the left, the editor on the right.
const int LX = 24, LW = 220, RX = LX + LW + 20, RW = W - RX - 12;
const int LABEL_W = 220, CX = RX + LABEL_W, CW = RW - LABEL_W;
const int TICK_COLS = 5, TICK_W = RW / TICK_COLS;

const Choice SIDE[] = {{"Left", CustomShot::Left}, {"Right", CustomShot::Right}, {"Either, at random", CustomShot::Random}};
const Choice OFFSET[] = {{"1 m", 1},   {"2 m", 2},   {"3 m", 3},   {"5 m", 5},   {"8 m", 8},
                         {"12 m", 12}, {"20 m", 20}, {"30 m", 30}, {"50 m", 50}};
const Choice SECS[] = {{"3 seconds", 3},   {"4 seconds", 4},   {"5 seconds", 5},   {"6 seconds", 6},  {"8 seconds", 8},
                       {"10 seconds", 10}, {"12 seconds", 12}, {"15 seconds", 15}, {"20 seconds", 20}};
const Choice PASS[] = {{"Early in the shot", CustomShot::Early},
                       {"Halfway through", CustomShot::Middle},
                       {"Late in the shot", CustomShot::Late},
                       {"Never (still coming)", CustomShot::Never}};
const Choice ZOOM[] = {{"Change With Distance", ZOOM_CHANGE},
                       {"Tight Zoom", ZOOM_TIGHT},
                       {"Medium Zoom", ZOOM_MEDIUM},
                       {"Wide Shot", ZOOM_WIDE}};
const Choice SHAKE[] = {{"Off", 0}, {"Gentle shake", 0.5}, {"Normal shake", 1.0}, {"Strong shake", 1.6}};
const Choice WHERE[] = {{"Anywhere", CustomShot::Anywhere},
                        {"Straights only", CustomShot::Straights},
                        {"Bends only", CustomShot::Bends}};

const char* NORMAL_NOTE = "Changes apply at once, even in active replays.";
}  // namespace

// One drop-down list: how it reads and writes its setting (as a number).
struct ShotsPage::Field {
    const char* label;
    const Choice* choices;
    int count;
    double (*get)(const CustomShot&);
    void (*set)(CustomShot&, double);
};

namespace {
using Field = ShotsPage::Field;
const Field POSITION[] = {
    {"Side of the road", SIDE, 3, [](const CustomShot& s) { return double(s.side); },
     [](CustomShot& s, double v) { s.side = CustomShot::Side(int(v)); }},
    {"Distance from the racing line", OFFSET, 9, [](const CustomShot& s) { return s.offset; },
     [](CustomShot& s, double v) { s.offset = v; }},
};
const Field SHOT[] = {
    {"Shot time", SECS, 9, [](const CustomShot& s) { return s.secs; }, [](CustomShot& s, double v) { s.secs = v; }},
    {"Car passes the camera", PASS, 4, [](const CustomShot& s) { return double(s.pass); },
     [](CustomShot& s, double v) { s.pass = CustomShot::Pass(int(v)); }},
    {"Zoom", ZOOM, 4, [](const CustomShot& s) { return s.zoom; }, [](CustomShot& s, double v) { s.zoom = v; }},
    {"Handheld", SHAKE, 4, [](const CustomShot& s) { return s.shake; }, [](CustomShot& s, double v) { s.shake = v; }},
    {"Used on", WHERE, 3, [](const CustomShot& s) { return double(s.where); },
     [](CustomShot& s, double v) { s.where = CustomShot::Where(int(v)); }},
};
std::vector<const Field*> all_fields() {
    std::vector<const Field*> f;
    for (const Field& x : POSITION) f.push_back(&x);
    for (const Field& x : SHOT) f.push_back(&x);
    return f;
}
const std::vector<const Field*>& fields() {
    static const std::vector<const Field*> f = all_fields();
    return f;
}
}  // namespace

void ShotsPage::build() {
    int y = 12;
    add("STATIC", "Your shot types", SS_LEFT, LX, y, LW, 24, 0, host_.ui->bold);
    list_ = add("LISTBOX", "", LBS_NOTIFY | WS_BORDER | WS_VSCROLL | WS_TABSTOP | LBS_NOINTEGRALHEIGHT, LX, y + 28,
                LW, 300, ID_LIST);
    int by = y + 28 + 308;
    new_ = add("BUTTON", "New", BS_PUSHBUTTON | WS_TABSTOP, LX, by, 70, 30, ID_NEW);
    copy_ = add("BUTTON", "Copy", BS_PUSHBUTTON | WS_TABSTOP, LX + 75, by, 70, 30, ID_COPY);
    delete_ = add("BUTTON", "Delete", BS_PUSHBUTTON | WS_TABSTOP, LX + 150, by, 70, 30, ID_DELETE);
    add("STATIC", "You can include these shots in your custom camera types on the previous tab.", SS_LEFT, LX,
        by + 40, LW, 100);

    auto children = [this] {
        std::vector<HWND> c;
        for (HWND h = GetWindow(hwnd_, GW_CHILD); h; h = GetWindow(h, GW_HWNDNEXT)) c.push_back(h);
        return c;
    };
    std::vector<HWND> left = children();
    add("STATIC", "Name", SS_LEFT, RX, y + 4, 60, 24);
    name_ = add("EDIT", "", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, RX + 60, y, RW - 160, 28, ID_NAME);
    SendMessageA(name_, EM_LIMITTEXT, MAX_NAME, 0);
    rename_ = add("BUTTON", "Rename", BS_PUSHBUTTON | WS_TABSTOP, RX + RW - 92, y, 92, 28, ID_RENAME);
    y += 36;
    note_ = add("STATIC", "", SS_LEFT | SS_NOPREFIX, RX, y, RW, 24);
    y += 28;

    int id = ID_COMBO;
    auto rows = [&](const Field* f, int n) {
        for (int i = 0; i < n; ++i, y += ROW_H) {
            add("STATIC", f[i].label, SS_LEFT, RX + 12, y + 4, LABEL_W - 16, 24);
            combos_.push_back(add("COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, CX, y, CW, 260, id++));
        }
    };
    add("STATIC", "Camera position", SS_LEFT, RX, y + 6, RW, 24, 0, host_.ui->bold);
    y += 32;
    rows(POSITION, 2);
    add("STATIC", "(Left and right as seen from the camera, looking back at the car.)", SS_LEFT, RX + 12, y, RW - 12,
        24);
    y += 30;
    add("STATIC", "Heights which the shot can select from:", SS_LEFT, RX + 12, y, RW - 12, 24);
    y += 28;
    for (int k = 0; k < HEIGHT_RANGES; ++k)
        heights_.push_back(add("BUTTON", HEIGHTS[k].label, BS_AUTOCHECKBOX | WS_TABSTOP, RX + 12 + (k % TICK_COLS) * TICK_W,
                               y + (k / TICK_COLS) * 28, TICK_W - 4, 24, ID_HEIGHT + k));
    y += 2 * 28 + 10;
    add("STATIC", "Shot", SS_LEFT, RX, y + 6, RW, 24, 0, host_.ui->bold);
    y += 32;
    rows(SHOT, 5);

    for (HWND h : children())
        if (std::find(left.begin(), left.end(), h) == left.end()) editor_.push_back(h);
    // Shown instead of the editor while there are no shot types.
    empty_ = add("STATIC", "No shot types yet: press New to make one.", SS_LEFT | SS_NOPREFIX, RX, 12 + 36, RW, 24);
    content_h_ = host_.ui->px(std::max(y, by + 112) + 12);
    fill_list(host_.set->cams.shots.empty() ? "" : host_.set->cams.shots.front().name);
}

void ShotsPage::fill_list(const std::string& select) {
    filling_ = true;
    SendMessageA(list_, LB_RESETCONTENT, 0, 0);
    int sel = 0, i = 0;
    for (const CustomShot& s : host_.set->cams.shots) {
        SendMessageA(list_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s.name.c_str()));
        if (s.name == select) sel = i;
        ++i;
    }
    SendMessageA(list_, LB_SETCURSEL, i ? sel : -1, 0);
    filling_ = false;
    show_selected();
}

void ShotsPage::show_selected() {
    const auto& shots = host_.set->cams.shots;
    LRESULT i = SendMessageA(list_, LB_GETCURSEL, 0, 0);
    current_ = i >= 0 && size_t(i) < shots.size() ? shots[i].name : "";
    filling_ = true;
    if (const CustomShot* s = selected()) {
        SetWindowTextA(name_, s->name.c_str());
        for (size_t c = 0; c < combos_.size(); ++c) {
            const Field& f = *fields()[c];
            fill_choices(combos_[c], f.choices, f.count, f.get(*s));
        }
        for (int k = 0; k < HEIGHT_RANGES; ++k)
            SendMessageA(heights_[k], BM_SETCHECK, (s->heights >> k) & 1 ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    filling_ = false;
    enable_editor();
}

CustomShot* ShotsPage::selected() {
    for (CustomShot& s : host_.set->cams.shots)
        if (s.name == current_) return &s;
    return nullptr;
}

void ShotsPage::set_note(const char* text) {
    SetWindowTextA(note_, text ? text : NORMAL_NOTE);
}

void ShotsPage::enable_editor() {
    bool have = selected() != nullptr, edit = have;
    // Without a shot type the editor is replaced by one line of text.
    for (HWND h : editor_) ShowWindow(h, have ? SW_SHOW : SW_HIDE);
    ShowWindow(empty_, have ? SW_HIDE : SW_SHOW);
    EnableWindow(name_, edit);
    EnableWindow(rename_, edit);
    for (HWND c : combos_) EnableWindow(c, edit);
    for (HWND c : heights_) EnableWindow(c, edit);
    EnableWindow(copy_, have);
    EnableWindow(delete_, edit);
    set_note();
}

void ShotsPage::refresh() { fill_list(current_); }

void ShotsPage::add_shot(bool copy) {
    SlotConfig& cams = host_.set->cams;
    const CustomShot* base = copy ? selected() : nullptr;
    CustomShot s = base ? *base : CustomShot{};
    s.name = cams.unused_shot_name(base ? base->name : "My shot");
    cams.shots.push_back(s);
    host_.changed();
    names_changed_();
    fill_list(s.name);
    SetFocus(name_);
    SendMessageA(name_, EM_SETSEL, 0, -1);
}

void ShotsPage::delete_shot() {
    if (!selected()) return;
    std::string msg = "Delete the shot type \"" + current_ + "\"?\nCamera types that use it stop using it.";
    if (MessageBoxA(GetAncestor(hwnd_, GA_ROOT), msg.c_str(), "Roadside Camera Mod", MB_OKCANCEL | MB_ICONQUESTION) !=
        IDOK)
        return;
    host_.set->cams.remove_shot(current_);
    host_.changed();
    names_changed_();
    fill_list("");
}

void ShotsPage::apply_name() {
    if (!selected()) return;
    char buf[64] = {};
    GetWindowTextA(name_, buf, sizeof buf);
    std::string name = buf;
    if (name == current_) return;
    std::string problem = name_problem(name, "shot type");
    if (problem.empty() && (host_.set->cams.find_shot(name) || is_builtin_shot_name(name)))
        problem = "There is already a shot type with that name.";
    if (!problem.empty()) {
        MessageBoxA(GetAncestor(hwnd_, GA_ROOT), problem.c_str(), "Roadside Camera Mod", MB_OK | MB_ICONINFORMATION);
        SetWindowTextA(name_, current_.c_str());
        return;
    }
    host_.set->cams.rename_shot(current_, name);
    host_.changed();
    names_changed_();
    fill_list(name);
}

void ShotsPage::apply_combos() {
    CustomShot* s = selected();
    if (!s) return;
    for (size_t c = 0; c < combos_.size(); ++c) {
        const Field& f = *fields()[c];
        LRESULT i = SendMessageA(combos_[c], CB_GETCURSEL, 0, 0);
        // Keep hand-edited values (cameras.ini) the list can't show.
        if (i >= 0 && i < f.count && nearest_choice(f.choices, f.count, f.get(*s)) != i) f.set(*s, f.choices[i].value);
    }
    host_.changed();
}

void ShotsPage::apply_heights(int clicked) {
    CustomShot* s = selected();
    if (!s) return;
    unsigned bits = 0;
    for (int k = 0; k < HEIGHT_RANGES; ++k)
        if (SendMessageA(heights_[k], BM_GETCHECK, 0, 0) == BST_CHECKED) bits |= 1u << k;
    if (!bits) {   // at least one range stays ticked
        SendMessageA(heights_[clicked], BM_SETCHECK, BST_CHECKED, 0);
        set_note("Keep at least one height ticked.");
        return;
    }
    set_note();
    s->heights = bits;
    host_.changed();
}

void ShotsPage::command(int id, int code) {
    if (filling_) return;
    if (id == ID_LIST && code == LBN_SELCHANGE) show_selected();
    else if (id == ID_NEW && code == BN_CLICKED) add_shot(false);
    else if (id == ID_COPY && code == BN_CLICKED) add_shot(true);
    else if (id == ID_DELETE && code == BN_CLICKED) delete_shot();
    else if (id == ID_RENAME && code == BN_CLICKED) apply_name();
    else if (id >= ID_COMBO && id < ID_COMBO + int(combos_.size()) && code == CBN_SELCHANGE) apply_combos();
    else if (id >= ID_HEIGHT && id < ID_HEIGHT + HEIGHT_RANGES && code == BN_CLICKED) apply_heights(id - ID_HEIGHT);
}
