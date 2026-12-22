#include "camtrail.h"
#include "gameaddr.h"
#include <cstdio>

using namespace gameaddr;

namespace {
std::string hex(uint64_t v) {
    char s[24];
    std::snprintf(s, sizeof s, "0x%llx", static_cast<unsigned long long>(v));
    return s;
}

// The object that the pointer at `at` leads to, if it is of class `cls`.
TrailEnd::State object_at(const GameProcess& g, uint64_t at, uint64_t cls, const char* name, uint64_t& object,
                          std::string& problem) {
    uint64_t found = 0;
    if (!g.get(at, object) || !object) {
        problem = std::string("no ") + name + " at " + hex(at);
        return TrailEnd::State::Empty;
    }
    if (!g.get(object, found) || found != g.base() + cls) {
        problem = std::string("what should be the ") + name + ", at " + hex(object) + ", is something else (class " +
                  hex(found) + ", not " + hex(g.base() + cls) + ")";
        return TrailEnd::State::WrongClass;
    }
    return TrailEnd::State::Good;
}
}  // namespace

TrailEnd follow_trail(const GameProcess& g) {
    TrailEnd end;
    uint64_t root = 0, camera = 0;
    end.state = object_at(g, g.base() + CAMERA_ROOT, CAMERA_ROOT_CLASS, "camera object", root, end.problem);
    if (end.state != TrailEnd::State::Good) return end;
    end.state = object_at(g, root + REPLAY_CAMERA, REPLAY_CAMERA_CLASS, "replay camera", camera, end.problem);
    if (end.state != TrailEnd::State::Good) return end;
    end.live.push_back(camera + LIVE_POSITION);
    std::string ignored;   // the trail is good without the second one
    if (object_at(g, root + REPLAY_CAMERA_2, REPLAY_CAMERA_CLASS, "replay camera", camera, ignored) == TrailEnd::State::Good)
        end.live.push_back(camera + LIVE_POSITION);
    return end;
}

void CameraTrail::note(double now, const TrailEnd& end) {
    if (end.state == TrailEnd::State::Good) {
        if (!works_) sayf(detail_, "camera trail works: replay camera at %s, no searches needed", hex(end.live.front()).c_str());
        works_ = true, told_failure_ = false, failing_since_ = -1;
        return;
    }
    if (failing_since_ < 0) failing_since_ = now;
    if (works_ && now - failing_since_ < PATIENCE) return;
    works_ = false;
    if (told_failure_) return;
    told_failure_ = true;
    sayf(detail_, "CAMERA TRAIL FAILS: %s. Searching the memory instead. If this happens in every replay, a game "
         "update has probably moved it (gameaddr.h)", end.problem.c_str());
}
