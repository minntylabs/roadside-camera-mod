// "Replay camera slots" tab of the settings window: what each of the game's 15 replay camera menu entries shows.
#pragma once
#include "slots.h"
#include "win_ui.h"
#include <array>

class SlotsPage : public Page {
public:
    using Page::Page;

    void refresh() override;   // slot lists (type names may have changed)
    void set_game_running(bool running) override;

protected:
    void build() override;
    void command(int id, int code) override;

private:
    void fill_slot(int s);

    std::array<HWND, SLOT_COUNT> combo_{};
    HWND note_ = nullptr;   // why the slots are locked (empty otherwise)
};
