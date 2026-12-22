// "Custom Shots" tab of the settings window: the player's own shot types
// (shottype.h). A list with New / Copy / Delete, and the editor: name,
// side and distance from the racing line, height ranges (tick boxes),
// shot time, when the car passes the camera, zoom, handheld shake and
// where on the track. Camera types pick how often to use each one
// (win_types.h).
#pragma once
#include "win_ui.h"
#include <vector>

class ShotsPage : public Page {
public:
    // `names_changed`: a shot type was added, renamed or deleted (camera
    // type rows need the new list).
    ShotsPage(PageHost& host, std::function<void()> names_changed)
        : Page(host), names_changed_(std::move(names_changed)) {}

    void refresh() override;
    struct Field;   // one setting of the shot type with its drop-down list

protected:
    void build() override;
    void command(int id, int code) override;

private:
    void fill_list(const std::string& select);
    void show_selected();
    CustomShot* selected();   // nullptr if none
    void add_shot(bool copy);
    void delete_shot();
    void apply_name();
    void apply_combos();
    void apply_heights(int clicked);
    void enable_editor();
    void set_note(const char* text = nullptr);   // nullptr: the normal note

    std::function<void()> names_changed_;
    HWND list_ = nullptr, new_ = nullptr, copy_ = nullptr, delete_ = nullptr, empty_ = nullptr;
    HWND name_ = nullptr, rename_ = nullptr, note_ = nullptr;
    std::vector<HWND> combos_;   // one per Field, in order
    std::vector<HWND> heights_;  // tick boxes, one per height range
    std::vector<HWND> editor_;   // every control of the editor (right side)
    std::string current_;        // name of the shot type shown ("" = none)
    bool filling_ = false;
};
