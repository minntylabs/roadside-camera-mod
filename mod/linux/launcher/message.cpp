// Pop-up messages (message.h).
#include "message.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <vector>

#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {
const char* TITLE = "Roadside Camera Mod";

// Runs one pop-up tool and waits for the player to close it. False if it is
// not installed or could not show the message.
bool show_with(std::vector<std::string> args) {
    auto start = std::chrono::steady_clock::now();
    pid_t pid = fork();
    if (pid < 0) return false;
    if (pid == 0) {
        int nowhere = open("/dev/null", O_WRONLY);
        if (nowhere >= 0) {
            dup2(nowhere, 1);
            dup2(nowhere, 2);
        }
        std::vector<char*> argv;
        for (std::string& a : args) argv.push_back(&a[0]);
        argv.push_back(nullptr);
        execvp(argv[0], argv.data());
        _exit(127);
    }
    int status = 0;
    if (waitpid(pid, &status, 0) != pid || !WIFEXITED(status)) return false;
    int code = WEXITSTATUS(status);
    if (code == 0) return true;
    // Closing the window with Esc can also give an error code; a tool that
    // could not open its window gives up at once.
    return code < 126 && std::chrono::steady_clock::now() - start > std::chrono::milliseconds(500);
}

bool show_window(const std::string& text) {
    if (!std::getenv("DISPLAY") && !std::getenv("WAYLAND_DISPLAY")) return false;
    const std::vector<std::vector<std::string>> tools = {
        {"zenity", "--error", "--no-markup", "--width=420", std::string("--title=") + TITLE, "--text=" + text},
        {"kdialog", "--title", TITLE, "--error", text},
        {"yad", "--image=dialog-error", "--no-markup", "--button=OK:0", std::string("--title=") + TITLE, "--text=" + text},
        {"gxmessage", "-title", TITLE, "-center", text},
        {"xmessage", "-title", TITLE, "-center", text},
        {"notify-send", TITLE, text},
    };
    for (const auto& tool : tools)
        if (show_with(tool)) return true;
    return false;
}
}  // namespace

void show_problem(const std::string& text, const std::string& log_file) {
    std::fprintf(stderr, "%s: %s\n", TITLE, text.c_str());
    if (show_window(text)) return;
    std::ofstream(log_file) << text << "\n";
}
