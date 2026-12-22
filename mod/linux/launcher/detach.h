// Starts a program that is on its own: it outlives this one and roadside.exe,
// and holds nothing open of the game's Wine session. (Proton starts the game
// only once everything in that session has ended.)
#pragma once
#include <string>
#include <vector>

// Runs `args` (args[0]: the program's path) with exactly the environment
// `env`, no keyboard input and no output. Does not wait for it to end. False
// with errno set if it could not be started.
bool start_detached(const std::vector<std::string>& args, const std::vector<std::string>& env);
