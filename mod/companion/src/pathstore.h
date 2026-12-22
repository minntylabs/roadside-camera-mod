// Race lines on disk: recorded from the game's telemetry ("Data Out",
// UDP 127.0.0.1:5300) while the player races, and loaded again so the
// replay of that race can place the Roadside camera beside the real line.
// Files: <dir>\race-YYYYMMDD-HHMMSS-NN.path: "# clock <offset>" (game
// clock minus race time, measured while racing; gameclock.h), "# car <n>"
// (the car's number in the game, if known), then one "x y z race_time"
// line per point.
// Only the newest MAX_PATHS are kept; replays use the newest one.
//
// What the game sends (measured with tools/autopilot/racelog.py):
//   - race position (byte 314) is 0 in free roam and 1.. during an event;
//   - a rewind pauses the data (all zeros, "racing" off), then driving
//     resumes with the race clock (float at 308) a few seconds lower;
//   - restarting an event starts the race clock again from ~0;
//   - the replay of an event sends all zeros; a replay of free roam sends
//     the replayed car's data as if driving.
// So: record only while race position is set; when the clock goes back
// by up to REWIND_MAX seconds, cut the line back to that time (rewind); a
// bigger step back, or one to the line's start, starts a new line (a
// restart, or a replay). The open line is written to disk at every pause,
// so it is there when the player goes straight from the finish to the
// replay.
// A replay has the car at the same place at the same race time as the
// saved line (RacePath::same_drive). It is never written: the line
// recorded while racing stays, and becomes the newest again if the whole
// replay was watched. The same road raced again has other times: a new
// line, and the older ones stay (their replays are told apart by them).
#pragma once
#include "racepath.h"
#include "say.h"
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// The saved race lines in `dir` (newest first).
std::vector<RacePath> load_paths(const std::string& dir);
// The newest saved race line in `dir`; false if there is none.
bool load_newest(const std::string& dir, RacePath& out);

// The newest saved line, kept loaded: read again only when the files changed.
class NewestLine {
public:
    explicit NewestLine(std::string dir) : dir_(std::move(dir)) {}
    // Looks at the files; true if line() is another one now.
    bool refresh();
    // Null if there is none. Never changes once handed out.
    std::shared_ptr<const RacePath> line() const { return line_; }

private:
    std::string dir_;
    std::string seen_;   // the newest file's name, time and size when last read
    std::shared_ptr<const RacePath> line_;
};

class PathRecorder {
public:
    using Clock = std::function<bool(float&)>;
    // `say`: messages to the player; `detail`: more, for the log file.
    explicit PathRecorder(Say say, Say detail = {}) : say_(std::move(say)), detail_(std::move(detail)) {}
    // Reads the game clock (gameclock.h); without it lines carry no clock
    // offset and replays can't use them.
    void set_clock(Clock c) { game_clock_ = std::move(c); }
    ~PathRecorder();
    // Starts listening; false if the port is taken (then nothing is recorded).
    bool open(const std::string& dir, int port = 5300);
    // Waits until a packet is there, `ms` at most.
    void wait(int ms) const;
    // Reads waiting telemetry packets; call often (cheap when idle). True if
    // there were any.
    bool poll();
    bool listening() const { return sock_ != ~uintptr_t(0); }

    // One telemetry sample (public for tests). `clock`: Data Out race time;
    // `car`: the car's number, 0 if not known.
    void add(bool racing, uint32_t ms, Vec3 p, float clock, int position, int car = 0);
    // One reading of the game clock taken with the newest sample (public for tests).
    void add_game_clock(float game_clock);

    // The last packet received (for --debug logging).
    struct Packet { bool racing = false; Vec3 p{}; float clock = 0; int position = 0; int car = 0; };
    const Packet& last() const { return last_pkt_; }

private:
    struct Point { Vec3 p; float clock; };
    // The open line compared with the saved ones.
    enum class Match { New, Part, Whole };   // Part, Whole: of a saved drive, so nothing to add
    struct Known {
        Match match = Match::New;
        std::string whole;                   // Whole: the saved line's file
        std::vector<std::string> replaced;   // lines of this drive that the open one covers and adds to
    };
    Known compare(const RacePath& line) const;
    void start();
    bool moved_away(const Packet& before, Vec3 p, float clock) const;
    bool clock_offset(float& median, float& lo, float& hi) const;
    bool write() const;
    bool save(RacePath& line, Known& known);
    void save();
    void close();
    Say say_, detail_;
    Clock game_clock_;
    std::vector<float> offsets_;       // game clock - race time, for the open line
    std::string dir_, base_;           // base_: open line's file, without ".path"
    uintptr_t sock_ = ~uintptr_t(0);
    std::vector<Point> pts_;           // the open line (empty: none)
    uint32_t last_ms_ = 0;
    float last_clock_ = 0;
    int car_ = 0;                      // the open line's car
    bool open_ = false, dirty_ = false;
    bool away_ = false;                // the car was moved off the line (moved_away)
    Packet last_pkt_;
};
