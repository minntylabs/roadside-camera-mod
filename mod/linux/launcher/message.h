// Tells the player what is wrong, on whatever desktop they use.
#pragma once
#include <string>

// Shows `text` in a pop-up window with the first tool that works, and in the
// terminal. If no tool works, writes it to `log_file` instead.
void show_problem(const std::string& text, const std::string& log_file);
