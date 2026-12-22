#include <winsock2.h>   // before windows.h
#include <windows.h>
#include "pathstore.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>

namespace {
const size_t MAX_PATHS = 40;
const uint32_t SAMPLE_MS = 100;     // keep 10 points a second
const float REWIND_MAX = 30.0f;     // clock back by up to this (s): a rewind, cut the line
const float RESTART = 1.0f;         // clock back to within this (s) of the line's start: a restart
const double TELEPORT = 100.0;      // a jump this big between samples is not driving...
const double TOP_SPEED = 150.0;     // ...unless telemetry was lost for long enough to drive it (m/s)
const float REWIND_TOLD = 0.5f;     // smaller ones are not logged: there could be one per sample
const float CLOCK_BACK = 0.05f;     // smaller steps back are jitter
const size_t MAX_OFFSETS = 20000;   // clock offset samples kept per line (~5 min at 60/s)

std::vector<std::string> path_files(const std::string& dir) {
    std::vector<std::string> names;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\race-*.path").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return names;
    do names.push_back(fd.cFileName); while (FindNextFileA(h, &fd));
    FindClose(h);
    std::sort(names.rbegin(), names.rend());   // names hold the time: newest first
    return names;
}
}  // namespace

std::vector<RacePath> load_paths(const std::string& dir) {
    std::vector<RacePath> out;
    for (const std::string& n : path_files(dir)) {
        RacePath p;
        if (p.load(dir + "\\" + n)) out.push_back(std::move(p));
    }
    return out;
}

bool load_newest(const std::string& dir, RacePath& out) {
    for (const std::string& n : path_files(dir))
        if (out.load(dir + "\\" + n)) return true;
    return false;
}

bool NewestLine::refresh() {
    std::string found;
    const std::vector<std::string> names = path_files(dir_);
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!names.empty() && GetFileAttributesExA((dir_ + "\\" + names.front()).c_str(), GetFileExInfoStandard, &d))
        found = names.front() + " " + std::to_string(d.ftLastWriteTime.dwHighDateTime) + " " +
                std::to_string(d.ftLastWriteTime.dwLowDateTime) + " " + std::to_string(d.nFileSizeLow);
    if (found == seen_) return false;
    seen_ = found;
    auto line = std::make_shared<RacePath>();
    line_ = load_newest(dir_, *line) ? line : nullptr;
    return true;
}

PathRecorder::~PathRecorder() {
    close();
    if (sock_ != ~uintptr_t(0)) closesocket(SOCKET(sock_));
}

bool PathRecorder::open(const std::string& dir, int port) {
    dir_ = dir;
    CreateDirectoryA(dir.c_str(), nullptr);
    WSADATA w;
    if (WSAStartup(MAKEWORD(2, 2), &w) != 0) return false;
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return false;
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(u_short(port));
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int buf = 4 << 20;
    setsockopt(s, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&buf), sizeof buf);
    u_long nb = 1;
    if (bind(s, reinterpret_cast<sockaddr*>(&a), sizeof a) != 0 || ioctlsocket(s, FIONBIO, &nb) != 0) {
        closesocket(s);
        return false;
    }
    sock_ = uintptr_t(s);
    return true;
}

void PathRecorder::wait(int ms) const {
    if (!listening()) {
        Sleep(DWORD(ms));
        return;
    }
    fd_set in;
    FD_ZERO(&in);
    FD_SET(SOCKET(sock_), &in);
    timeval most{0, ms * 1000};
    if (select(0, &in, nullptr, nullptr, &most) == SOCKET_ERROR) Sleep(DWORD(ms));
}

bool PathRecorder::poll() {
    if (!listening()) return false;
    unsigned char d[2048];
    int n;
    bool got = false;
    while ((n = recv(SOCKET(sock_), reinterpret_cast<char*>(d), sizeof d, 0)) >= 324) {
        got = true;
        int32_t racing, car;
        uint32_t ms;
        float xyz[3], clock;
        std::memcpy(&racing, d, 4);
        std::memcpy(&ms, d + 4, 4);
        std::memcpy(xyz, d + 244, 12);
        std::memcpy(&clock, d + 308, 4);
        std::memcpy(&car, d + 212, 4);
        add(racing != 0, ms, {xyz[0], xyz[1], xyz[2]}, clock, d[314], car);
    }
    // Pair the newest sample with the game clock read now (older samples
    // in a burst would be stale by a frame or more).
    float game;
    if (got && game_clock_ && game_clock_(game)) add_game_clock(game);
    return got;
}

void PathRecorder::add_game_clock(float game) {
    if (!open_ || !last_pkt_.racing || last_pkt_.position == 0) return;
    if (offsets_.size() < MAX_OFFSETS) offsets_.push_back(game - last_pkt_.clock);
}

void PathRecorder::add(bool racing, uint32_t ms, Vec3 p, float clock, int position, int car) {
    const Packet before = last_pkt_;
    last_pkt_ = {racing, p, clock, position, car};
    if (!racing) {                  // menu, pause or rewind: keep the line so far on disk
        if (dirty_) save();
        return;
    }
    if (position == 0) {            // driving outside an event: the race is over
        close();
        return;
    }
    bool cut = false;
    if (open_ && clock < last_clock_ - CLOCK_BACK) {
        bool to_start = pts_.size() > 1 && clock < pts_.front().clock + RESTART;
        if (last_clock_ - clock > REWIND_MAX || to_start) {
            sayf(detail_, "race time went back from %.2f to %.2f: a restart or a replay", last_clock_, clock);
            close();
        } else {                    // a rewind: drop what was undone
            while (!pts_.empty() && pts_.back().clock >= clock) pts_.pop_back();
            cut = true, away_ = false;
            if (last_clock_ - clock > REWIND_TOLD)
                sayf(detail_, "rewind: race line cut back from race time %.2f to %.2f", last_clock_, clock);
        }
    }
    if (!open_) {
        start();
    } else if (!cut) {
        away_ = moved_away(before, p, clock);
        if (away_ || ms - last_ms_ < SAMPLE_MS || clock <= last_clock_) return;   // a line's times must rise
    }
    pts_.push_back({p, clock});
    if (car > 0) car_ = car;
    last_ms_ = ms, last_clock_ = clock, dirty_ = true;
}

// Is the car somewhere it can't have driven to (e.g. moved to the podium)?
// Then nothing is recorded until it is back near the line's end. A long way
// driven while no telemetry arrived is not a move: the line goes on. (While
// the game itself pauses the data, "racing" off, the car doesn't drive.)
bool PathRecorder::moved_away(const Packet& before, Vec3 p, float clock) const {
    double lost = before.racing && !away_ ? clock - before.clock : 0.0;
    return norm(p - pts_.back().p) > std::max(TELEPORT, TOP_SPEED * lost);
}

void PathRecorder::start() {
    char name[64];
    std::time_t t = std::time(nullptr);
    std::strftime(name, sizeof name, "race-%Y%m%d-%H%M%S", std::localtime(&t));
    auto numbered = [&](int nn) {      // "-NN": unique, and sorts by age within a second
        char end[8];
        std::snprintf(end, sizeof end, "-%02d", nn);
        return dir_ + "\\" + name + end;
    };
    int nn = 99;
    while (nn > 0 && GetFileAttributesA((numbered(nn - 1) + ".path").c_str()) == INVALID_FILE_ATTRIBUTES) --nn;
    base_ = numbered(nn);
    pts_.clear();
    offsets_.clear();
    car_ = 0;
    open_ = true, dirty_ = false, away_ = false;
    say_("recording your race line (Data Out)...");
}

// Is the open line a drive that is already saved (its replay being watched)?
// Early in a new race it can look like Part of the last one (the same
// place on the grid at the same time); that ends once the drives differ.
PathRecorder::Known PathRecorder::compare(const RacePath& line) const {
    Known k;
    std::string mine = base_.substr(dir_.size() + 1) + ".path";
    for (const std::string& n : path_files(dir_)) {
        RacePath other;
        if (n == mine || !other.load(dir_ + "\\" + n) || !line.same_drive(other)) continue;
        // A line is of no use to a replay without the clock offset.
        bool adds = line.timed() == other.timed() ? !other.spans(line) : line.timed();
        if (line.spans(other)) {
            if (adds) { k.replaced.push_back(n); continue; }
            k.match = Match::Whole, k.whole = n;
            return k;
        }
        if (other.spans(line) || !adds) {
            k.match = Match::Part;
            return k;
        }
    }
    return k;
}

// Writes the open line to its file, unless that drive is already saved.
bool PathRecorder::save(RacePath& line, Known& known) {
    dirty_ = false;
    std::vector<Vec3> pts;
    std::vector<double> times;
    for (const Point& q : pts_) pts.push_back(q.p), times.push_back(q.clock);
    if (!line.build(pts, times)) return false;
    float off, lo, hi;
    if (clock_offset(off, lo, hi)) line.set_clock_offset(off);
    known = compare(line);
    if (known.match == Match::New) {
        const bool ok = write();
        sayf(detail_, "race line %s: race time %.2f to %.2f, %.0f m, %s", ok ? "written" : "could NOT be written",
             line.start_time(), line.end_time(), line.length(), line.timed() ? "with the game clock" : "no game clock");
        return ok;
    }
    sayf(detail_, "race line not kept: %s a drive already saved", known.match == Match::Whole ? "all of" : "part of");
    DeleteFileA((base_ + ".path").c_str());   // in case an earlier save took it for a new drive
    return false;
}

bool PathRecorder::write() const {
    std::string tmp = base_ + ".tmp";
    FILE* f = std::fopen(tmp.c_str(), "w");
    if (!f) return false;
    float off, lo, hi;
    if (clock_offset(off, lo, hi)) std::fprintf(f, "# clock %.3f\n", off);
    if (car_ > 0) std::fprintf(f, "# car %d\n", car_);
    for (const Point& q : pts_) std::fprintf(f, "%.2f %.2f %.2f %.3f\n", q.p.x, q.p.y, q.p.z, q.clock);
    if (std::fclose(f) != 0) { DeleteFileA(tmp.c_str()); return false; }
    return MoveFileExA(tmp.c_str(), (base_ + ".path").c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}

// Game clock minus race time for the open line: median of the readings
// (robust to a late packet or a menu read) and the range of the middle
// 90% (for the log: wide means the offset changed during the race).
bool PathRecorder::clock_offset(float& median, float& lo, float& hi) const {
    if (offsets_.empty()) return false;
    std::vector<float> o = offsets_;
    std::sort(o.begin(), o.end());
    median = o[o.size() / 2], lo = o[o.size() / 20], hi = o[o.size() - 1 - o.size() / 20];
    return true;
}

void PathRecorder::save() {
    RacePath line;
    Known known;
    save(line, known);
}

// Ends the open line. After a full replay the saved line is renamed, which
// makes it the newest; shorter recordings of the drive just saved go. Keeps
// the newest MAX_PATHS lines.
void PathRecorder::close() {
    if (!open_) return;
    RacePath line;
    Known known;
    bool saved = save(line, known);
    float off, lo, hi;
    bool timed = clock_offset(off, lo, hi);
    open_ = false;
    pts_.clear();
    offsets_.clear();
    if (known.match == Match::Whole)
        MoveFileExA((dir_ + "\\" + known.whole).c_str(), (base_ + ".path").c_str(), MOVEFILE_REPLACE_EXISTING);
    if (!saved) return;
    for (const std::string& n : known.replaced) DeleteFileA((dir_ + "\\" + n).c_str());
    char buf[200];
    if (timed)
        std::snprintf(buf, sizeof buf, "race line saved (%.0f m, clock offset %.3f, readings %.3f..%.3f):"
                      " its replay will use it", line.length(), off, lo, hi);
    else
        std::snprintf(buf, sizeof buf, "race line saved (%.0f m) WITHOUT the game clock: its replay"
                      " can't use it", line.length());
    say_(buf);
    auto names = path_files(dir_);
    for (size_t i = MAX_PATHS; i < names.size(); ++i) DeleteFileA((dir_ + "\\" + names[i]).c_str());
}
