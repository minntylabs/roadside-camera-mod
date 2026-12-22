#include "roadside.h"
#include <algorithm>

double zoom_fov(Vec3 cam, Vec3 car, double width, const Style& s) {
    double d = std::max(norm(car - cam), 1.0);
    double fov = 2.0 * std::atan(width / 2.0 / d) * 180.0 / 3.14159265358979323846;
    return std::min(std::max(fov, s.fov_min), s.fov_max);
}

void Roadside::set_path(const RacePath* line) {
    spots_ = line ? std::make_unique<PathSpots>(*line, s_) : nullptr;
}

void Roadside::forget() {
    if (spots_) spots_->reset();
    have_spot_ = false;
}

void Roadside::show_shot() {
    if (shot_.type == Shot::Game) {
        game_.show(shot_.game_cam, shot_time_);
        return;
    }
    game_.show_marker();
    cam_.set_pos(spot_);
}

void Roadside::restore(double t) {
    double progress;
    Vec3 car;
    if (shot_.type == Shot::Game && !game_.can_show(shot_.game_cam)) forget();   // tick() chooses another
    if (have_spot_ && spots_ && spots_->path().at_time(t, progress, car)) show_shot();
}

bool Roadside::tick(double now, double t) {
    if (!spots_ || !spots_->path().at_time(t, progress_, car_)) return false;
    if (spots_->update(now, t, progress_, shot_)) {
        spot_ = shot_.pos, have_spot_ = true, ++jumps_;
        shot_start_ = t, shot_time_ = 0;
        show_shot();
        // Fixed zoom: the car looks that wide halfway to the camera.
        double zoom = shot_.zoom;
        Vec3 half = spot_ + (car_ - spot_) * 0.5;
        fixed_fov_ = zoom == ZOOM_CHANGE ? 0 : zoom_fov(spot_, half, zoom, s_);
        if (shot_.fov > 0) fixed_fov_ = std::min(std::max(shot_.fov, s_.fov_min), s_.fov_max);
    }
    shot_time_ = t - shot_start_;
    if (game_.showing_game()) game_.move(shot_time_);
    else if (have_spot_) cam_.set_fov(fixed_fov_ > 0 ? fixed_fov_ : zoom_fov(spot_, car_, CHANGE_WIDTH, s_));
    return true;
}
