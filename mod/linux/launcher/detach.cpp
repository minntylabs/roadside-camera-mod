// Starting a program on its own (detach.h).
#include "detach.h"

#include <cerrno>
#include <csignal>
#include <cstdlib>

#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>

namespace {
std::vector<char*> pointers(const std::vector<std::string>& texts) {
    std::vector<char*> out;
    for (const std::string& t : texts) out.push_back(const_cast<char*>(t.c_str()));
    out.push_back(nullptr);
    return out;
}

// Closes every open file except input, output, errors and `keep`.
void close_others(int keep) {
    DIR* d = opendir("/proc/self/fd");
    if (!d) return;
    std::vector<int> open_ones;
    while (dirent* e = readdir(d)) {
        int fd = std::atoi(e->d_name);   // "." and "..": 0, never closed
        if (fd > 2 && fd != keep && fd != dirfd(d)) open_ones.push_back(fd);
    }
    closedir(d);
    for (int fd : open_ones) close(fd);
}
}  // namespace

bool start_detached(const std::vector<std::string>& args, const std::vector<std::string>& env) {
    std::vector<char*> argv = pointers(args), envp = pointers(env);
    int answer[2];   // gets errno if the program can't start; closes by itself if it does
    if (pipe2(answer, O_CLOEXEC) != 0) return false;
    pid_t pid = fork();
    if (pid < 0) {
        int why = errno;
        close(answer[0]), close(answer[1]);
        errno = why;
        return false;
    }
    if (pid == 0) {
        setsid();
        int nowhere = open("/dev/null", O_RDWR);
        for (int fd = 0; fd < 3; ++fd) dup2(nowhere, fd);
        close_others(answer[1]);
        if (chdir("/") != 0) _exit(127);   // not in the way of the mod's folder
        sigset_t none;
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, nullptr);
        for (int s : {SIGPIPE, SIGCHLD, SIGHUP, SIGINT, SIGQUIT, SIGTERM}) std::signal(s, SIG_DFL);
        execve(argv[0], argv.data(), envp.data());
        int why = errno;
        ssize_t ignored = write(answer[1], &why, sizeof why);
        (void)ignored;
        _exit(127);
    }
    close(answer[1]);
    int why = 0;
    ssize_t n;
    do n = read(answer[0], &why, sizeof why);
    while (n < 0 && errno == EINTR);
    close(answer[0]);
    if (n <= 0) return true;
    errno = why;
    return false;
}
