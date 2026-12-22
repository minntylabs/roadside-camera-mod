#include "racepath.h"
#include <algorithm>
#include <fstream>
#include <sstream>

namespace {
const double STEP = 1.0;        // metres between resampled points
const double MIN_MOVE = 0.3;    // logged points closer than this are dropped
const double EDGE_SECS = 2.0;   // at_time(): this far outside the recording holds its end
const double TOGETHER = 6.0;    // same_drive(): closer than this at the same time is the same place
const double IN_STEP = 0.95;    // ...for this share of the points: the same drive
const double GAP_SECS = 1.0;    // ...but where the other line has no points for longer, don't compare
}  // namespace

bool RacePath::load(const std::string& file) {
    std::ifstream f(file);
    if (!f) return false;
    std::vector<Vec3> pts;
    std::vector<double> times;
    bool timed = true, have_offset = false;
    double offset = 0;
    int car = 0;
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream in(line);
        if (line.rfind("# clock ", 0) == 0) {
            in.ignore(8);
            have_offset = bool(in >> offset);
            continue;
        }
        if (line.rfind("# car ", 0) == 0) {
            in.ignore(6);
            if (!(in >> car)) car = 0;
            continue;
        }
        Vec3 p;
        double t;
        if (!(in >> p.x >> p.y >> p.z)) continue;
        pts.push_back(p);
        if (in >> t) times.push_back(t);
        else timed = false;
    }
    size_t k = file.find_last_of("\\/");
    name_ = k == std::string::npos ? file : file.substr(k + 1);
    have_offset_ = have_offset, offset_ = offset, car_ = car;
    return build(pts, timed ? times : std::vector<double>());
}

bool RacePath::build(const std::vector<Vec3>& raw, const std::vector<double>& times) {
    bool timed = !times.empty() && times.size() == raw.size();
    std::vector<Vec3> p;
    std::vector<double> t;
    for (size_t j = 0; j < raw.size(); ++j) {
        if (!p.empty() && norm(raw[j] - p.back()) < MIN_MOVE) continue;
        if (timed && !t.empty() && times[j] <= t.back()) timed = false;   // must rise
        p.push_back(raw[j]);
        if (timed) t.push_back(times[j]);
    }
    if (p.size() < 2) return false;
    raw_.clear(), times_.clear(), raw_s_.clear();
    if (timed) {
        raw_ = p, times_ = t;
        double s = 0;
        for (size_t j = 0; j < p.size(); ++j) {
            if (j) s += norm(p[j] - p[j - 1]);
            raw_s_.push_back(s);
        }
    }
    pts_.clear();
    double seg_start = 0;   // progress at p[i]
    size_t i = 0;
    for (double s = 0;; s += STEP) {
        while (i + 1 < p.size() && seg_start + norm(p[i + 1] - p[i]) < s)
            seg_start += norm(p[i + 1] - p[i]), ++i;
        if (i + 1 >= p.size()) break;
        double len = norm(p[i + 1] - p[i]);
        pts_.push_back(p[i] + (p[i + 1] - p[i]) * ((s - seg_start) / len));
    }
    if (pts_.size() < 2) return false;
    length_ = STEP * double(pts_.size() - 1);
    dirs_.resize(pts_.size());
    for (size_t j = 0; j < pts_.size(); ++j) {
        Vec3 d = pts_[std::min(j + 1, pts_.size() - 1)] - pts_[j > 0 ? j - 1 : 0];
        d.y = 0;
        dirs_[j] = d * (1.0 / std::max(norm(d), 1e-9));
    }
    return true;
}

bool RacePath::at_time(double t, double& progress, Vec3& pos) const {
    if (!timed() || t < times_.front() - EDGE_SECS || t > times_.back() + EDGE_SECS) return false;
    size_t j = std::upper_bound(times_.begin(), times_.end(), t) - times_.begin();
    if (j == 0 || j == times_.size()) {   // just outside the recording: hold the end point
        size_t e = j ? j - 1 : 0;
        progress = std::min(raw_s_[e], length_), pos = raw_[e];
        return true;
    }
    double k = (t - times_[j - 1]) / (times_[j] - times_[j - 1]);
    progress = std::min(raw_s_[j - 1] + (raw_s_[j] - raw_s_[j - 1]) * k, length_);
    pos = raw_[j - 1] + (raw_[j] - raw_[j - 1]) * k;
    return true;
}

bool RacePath::same_drive(const RacePath& other) const {
    const std::vector<double>& times = other.times_;
    size_t shared = 0, together = 0;
    for (size_t i = 0; i < times_.size(); ++i) {
        size_t j = std::upper_bound(times.begin(), times.end(), times_[i]) - times.begin();
        if (j == 0 || j == times.size()) continue;   // the other wasn't recorded then
        Vec3 from = other.raw_[j - 1], step = other.raw_[j] - from;
        double secs = times[j] - times[j - 1];
        if (secs > GAP_SECS && norm(step) > TOGETHER) continue;   // telemetry was lost there
        ++shared;
        if (norm(from + step * ((times_[i] - times[j - 1]) / secs) - raw_[i]) < TOGETHER) ++together;
    }
    return shared > 0 && double(together) >= IN_STEP * double(shared);
}

bool RacePath::spans(const RacePath& other) const {
    return !times_.empty() && !other.times_.empty() && times_.front() <= other.times_.front() + EDGE_SECS &&
           times_.back() >= other.times_.back() - EDGE_SECS;
}

size_t RacePath::index(double s) const {
    double i = std::round(s / STEP);
    return size_t(std::min(std::max(i, 0.0), double(pts_.size() - 1)));
}

double RacePath::turn(double s, double span) const {
    Vec3 a = direction(s - span), b = direction(s + span);
    double cross = a.z * b.x - a.x * b.z;   // component of b along right_of(a)
    return std::atan2(cross, dot(a, b));
}

void RacePath::nearest(const Vec3& p, double lo, double hi, double& s, double& dist) const {
    size_t i0 = index(lo), i1 = index(hi), best = i0;
    double bd = 1e300;
    for (size_t i = i0; i <= i1; ++i) {
        Vec3 d = pts_[i] - p;
        double q = dot(d, d);
        if (q < bd) bd = q, best = i;
    }
    s = STEP * double(best);
    dist = std::sqrt(bd);
}
