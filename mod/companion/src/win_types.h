// "Customize Cameras" tab of the settings window: the list of camera types
// with New / Copy / Delete, and the editor: name, and how often each shot
// type appears - the built-in ones, the player's custom shot types
// (win_shots.h) and the game's own cameras (how often, how long their shots
// are, and a checkbox for each). On built-in camera types only the game's
// cameras can be changed, and the custom shot types are not shown.
#pragma once
#include "win_ui.h"
#include <vector>

class TypesPage : public Page {
public:
    // `types_changed`: a type was added, renamed or deleted (slot lists
    // need the new names).
    TypesPage(PageHost& host, std::function<void()> types_changed)
        : Page(host), types_changed_(std::move(types_changed)) {}

    void refresh() override;   // also: the custom shot types changed
    void set_game_running(bool running) override;
    struct Field;   // one number of the camera type with its drop-down list

protected:
    void build() override;
    void command(int id, int code) override;

private:
    void add_combo(const Field& f, int x, int y, int w, int id);
    void build_lower_rows();         // everything below the built-in shot types
    int build_shot_rows(int y);      // one row per custom shot type; y (units) below them
    void build_game_rows(int y);     // the game's cameras, from y (units) down
    void apply_game_level();
    void apply_game_length();
    void apply_game_ticks();
    void enable_game_rows();
    void fill_list(const std::string& select);
    void show_selected();
    CameraType* selected();          // the type shown
    CameraType* selected_custom();   // nullptr if a built-in type (or none) is selected
    void add_type(bool copy);
    void delete_type();
    void apply_name();
    void apply_rows();
    void enable_editor();

    std::function<void()> types_changed_;
    HWND list_ = nullptr, new_ = nullptr, copy_ = nullptr, delete_ = nullptr;
    HWND name_ = nullptr, rename_ = nullptr, note_ = nullptr;
    std::vector<HWND> combos_;          // the drop-down lists, in order
    std::vector<const Field*> fields_;  // what each one shows
    std::vector<HWND> shot_rows_;       // custom shot and game camera rows: all their controls...
    std::vector<HWND> shot_combos_;     // ...the shot rows' drop-down lists...
    std::vector<std::string> shot_names_;   // ...and which shot type each is
    HWND game_level_ = nullptr;         // "Include game cameras"
    HWND length_label_ = nullptr, game_length_ = nullptr;   // "Game camera shot length"
    HWND game_label_ = nullptr;         // "Game cameras to include:"
    std::vector<HWND> game_ticks_;      // its checkboxes, one per slot
    bool for_builtin_ = false;          // what the lower rows were made for
    int shots_y_ = 0;                   // units: where the rows below the built-in shot types start
    int list_bottom_ = 0;               // units: bottom of the left column
    std::string current_;   // name of the type shown
    bool running_ = false, filling_ = false;
};
