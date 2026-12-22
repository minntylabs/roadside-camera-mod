// The environment as it was before Proton added its own settings. Programs
// that roadside.exe starts inherit those, and Steam would hand them on to
// every game it starts.
#pragma once
#include <string>
#include <vector>

// `env`: NAME=value entries, as in the C variable environ.
std::vector<std::string> without_proton(const std::vector<std::string>& env);
