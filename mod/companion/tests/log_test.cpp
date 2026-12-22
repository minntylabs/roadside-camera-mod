// Offline check of the log (activity.h, logqueue.h, logfiles.h, slowsteps.h),
// no game needed: log_test.exe <empty folder>
#include "../src/activity.h"
#include "../src/slowsteps.h"
#include "../src/version.h"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>

namespace {
int failed = 0;
void check(const char* what, bool ok) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    failed += !ok;
}

std::vector<std::string> files(const std::string& dir) {
    std::vector<std::string> names;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return names;
    do if (fd.cFileName[0] != '.') names.push_back(fd.cFileName); while (FindNextFileA(h, &fd));
    FindClose(h);
    std::sort(names.begin(), names.end());
    return names;
}

std::string text_of(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

std::vector<std::string> lines_of(const std::string& text) {
    std::vector<std::string> out;
    std::istringstream in(text);
    for (std::string l; std::getline(in, l);) out.push_back(l);
    return out;
}

// An empty folder below the test's.
std::string fresh(const std::string& dir) {
    for (const std::string& f : files(dir)) DeleteFileA((dir + "\\" + f).c_str());
    return dir;
}

bool has(const std::string& text, const char* s) { return text.find(s) != std::string::npos; }

double ms_since(const LARGE_INTEGER& from) {
    LARGE_INTEGER now, per_s;
    QueryPerformanceCounter(&now), QueryPerformanceFrequency(&per_s);
    return 1000.0 * double(now.QuadPart - from.QuadPart) / double(per_s.QuadPart);
}

// Runs `work(n)` on `count` threads at once.
void on_threads(int count, const std::function<void(int)>& work) {
    struct Job { const std::function<void(int)>* work; int n; };
    std::vector<Job> jobs;
    for (int n = 0; n < count; ++n) jobs.push_back({&work, n});
    std::vector<HANDLE> threads;
    for (Job& j : jobs)
        threads.push_back(CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
            auto* job = static_cast<Job*>(p);
            return (*job->work)(job->n), 0;
        }, &j, 0, nullptr));
    for (HANDLE t : threads) WaitForSingleObject(t, INFINITE), CloseHandle(t);
}

void check_sessions(const std::string& dir) {
    fresh(dir);
    { LogFiles f(dir, "first", false); f.write("a line\n"); }
    const std::string first = files(dir).at(0);
    { LogFiles f(dir, "again", true); f.write("another\n"); }
    std::string t = text_of(dir + "\\" + first);
    check("reopened: goes on in the same file", files(dir).size() == 1 && has(t, "first\na line\n") && has(t, "again\nanother\n"));
    for (int k = 1; k <= 9; ++k) std::ofstream(dir + "\\roadside-2020010" + std::to_string(k) + "-120000.log") << "old";
    { LogFiles f(dir, "newest", false); }
    auto now = files(dir);
    check("only the newest sessions are kept", now.size() == size_t(LogFiles::KEEP) &&
          now[0] == "roadside-20200106-120000.log" && std::count(now.begin(), now.end(), first));

    fresh(dir);
    std::ofstream(dir + "\\notes.log") << "the player's";
    std::ofstream(dir + "\\roadside-20200101-000000.log") << "old";
    std::ofstream(dir + "\\roadside-20200101-000000-earlier.log") << "old";
    for (int k = 0; k < 6; ++k) std::ofstream(dir + "\\roadside-2099010" + std::to_string(k + 1) + "-000000.log") << "from a wrong clock";
    LogFiles f(dir, "own", false);
    f.write("still written\n");
    now = files(dir);
    const auto own = std::find_if(now.begin(), now.end(), [&](const std::string& n) { return has(text_of(dir + "\\" + n), "own\nstill"); });
    check("both files of an old session go, other files and the open one stay",
          now.size() == size_t(LogFiles::KEEP) + 1 && now[0] == "notes.log" && own != now.end() && !has(now[1], "2020"));
    fresh(dir);
    { LogFiles g(dir, "reopened first", true); }
    check("reopened without an earlier log: a new one", !files(dir).empty());
}

void check_size(const std::string& dir) {
    fresh(dir);
    const uint64_t most = 10000;
    {
        LogFiles f(dir, "the version", false, most);
        for (int k = 0; k < 2000; ++k) f.write("line number " + std::to_string(k) + "\n");
    }
    const auto names = files(dir);
    uint64_t largest = 0;
    bool headed = names.size() == 2;
    std::string all;
    for (const std::string& n : names) {   // "-earlier" sorts before ".log"
        const std::string t = text_of(dir + "\\" + n);
        largest = std::max<uint64_t>(largest, t.size()), headed = headed && has(t.substr(0, 60), "the version");
        all += t;
    }
    check("long session: two files at most, each within the limit", names.size() == 2 && largest <= most + 100);
    check("...each starts with the version", headed);
    int next = -1;
    bool whole = true;
    for (const std::string& l : lines_of(all)) {
        int k;
        if (std::sscanf(l.c_str(), "line number %d", &k) != 1) continue;
        whole = whole && (next < 0 || k == next), next = k + 1;
    }
    check("...and the latest lines are there without a gap", whole && next == 2000);
}

void check_activity(const std::string& dir) {
    fresh(dir);
    const int threads = 6, each = 2000;
    std::string path;
    {
        Activity log(dir, "heading of the session");
        path = dir + "\\" + files(dir).at(0);
        log.say("for the player"), log.detail("for the file");
        const auto shown = log.take();
        check("window: messages without the details",
              shown.size() == 1 && shown[0].size() == 9 + 14 && shown[0].substr(9) == "for the player" && log.take().empty());
        Sleep(1000);
        std::string t = text_of(path);
        check("within a second the file has both", has(t, "for the player") && has(t, "for the file"));
        on_threads(threads, [&](int n) {
            for (int k = 0; k < each; ++k) {
                const std::string line = "thread " + std::to_string(n) + " line " + std::to_string(k);
                if (k % 100) log.detail(line);
                else log.say(line);
            }
        });
        log.detail("last before flush"), log.flush();
        check("flush: all is there at once", has(text_of(path), "last before flush\n"));
        log.detail("last before the end");
    }
    const auto lines = lines_of(text_of(path));
    check("the end of the program loses nothing", !lines.empty() && has(lines.back(), "last before the end"));
    check("starts with the heading", has(lines.at(0), "heading of the session"));
    std::map<int, int> next;
    bool order = true, stamps = true, rising = true;
    std::string before;
    for (const std::string& l : lines) {
        int y, mo, d, h, mi, s, ms, n, k;
        stamps = stamps && std::sscanf(l.c_str(), "%4d-%2d-%2d %2d:%2d:%2d.%3d ", &y, &mo, &d, &h, &mi, &s, &ms) == 7;
        rising = rising && l.substr(0, 23) >= before, before = l.substr(0, 23);
        if (l.size() > 24 && std::sscanf(l.c_str() + 24, "thread %d line %d", &n, &k) == 2) order = order && next[n]++ == k;
    }
    bool complete = next.size() == size_t(threads);
    for (const auto& t : next) complete = complete && t.second == each;
    check("several threads: every line once, each thread's in order", order && complete);
    check("every line has date and time to the millisecond, never running back", stamps && rising);
}

void check_slow_disk() {
    int got = 0;
    double longest = 0;
    {
        LogQueue q([&](const std::string& t) { Sleep(400), got += int(std::count(t.begin(), t.end(), '\n')); });
        for (int k = 0; k < 1000; ++k) {
            LARGE_INTEGER a;
            QueryPerformanceCounter(&a), q.add("a line"), longest = std::max(longest, ms_since(a));
            Sleep(1);
        }
        check("slow disk: flush gives up in time", !q.flush(50));
    }
    std::printf("      longest call %.2f ms while each write took 400 ms\n", longest);
    check("slow disk: the caller never waits for it, nothing is lost", longest < 50 && got == 1000);

    std::string all;
    {
        HANDLE go = CreateEventA(nullptr, TRUE, FALSE, nullptr);
        LogQueue q([&](const std::string& t) { WaitForSingleObject(go, INFINITE), all += t; });
        const std::string line(1000, 'x');
        for (int k = 0; k < 5000; ++k) q.add(line);
        SetEvent(go), q.flush(5000), q.add("works again"), q.flush(5000);
        CloseHandle(go);
    }
    check("disk hangs: memory use stays limited, and the log says that lines are missing",
          all.size() < 3u << 20 && has(all, "lines lost") && has(all, "works again"));
}

void check_slow_steps() {
    std::vector<std::string> said;
    SlowSteps s([&](const char* m) { said.push_back(m); });
    double now = 100;
    for (int k = 0; k < 1000; ++k) s.step(now += 0.002, 0.001, 0.002);
    check("normal camera steps: nothing said", said.empty());
    s.step(now += 0.05, 0.05, 0);
    check("slow camera step: said at once", said.size() == 1 && has(said[0], "slow camera step: 50 ms"));
    for (int k = 0; k < 100; ++k) s.step(now += 0.03, 0, k == 50 ? 0.08 : 0.03);
    check("...more of them: not a line each", said.size() == 1);
    for (int k = 0; k < 10000; ++k) s.step(now += 0.002, 0.001, 0);
    check("...but summed up", said.size() == 2 && has(said[1], "100 more times") && has(said[1], "longest 80 ms"));
    s.step(now += 0.04, 0.001, 0.04);
    check("late step: said", said.size() == 3 && has(said[2], "40 ms late"));
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return std::printf("usage: log_test <empty folder>\n"), 2;
    const std::string dir = argv[1];
    CreateDirectoryA(dir.c_str(), nullptr);
    std::printf("      version: %s\n", mod_version().c_str());
    check_sessions(dir + "\\sessions");
    check_size(dir + "\\size");
    check_activity(dir + "\\activity");
    check_slow_disk();
    check_slow_steps();
    std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
    return failed ? 1 : 0;
}
