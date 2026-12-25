#include "ui/map/MapCamera.hpp"

#include <algorithm>
#include <cmath>

#include "ui/GameScreenShared.hpp"
#include "ui/Ui.hpp"
#include "world/Map.hpp"

namespace im {

using namespace screen;

void MapCamera::place(sf::FloatRect area, const Map& map) {
    area_ = area;
    mapW_ = map.w;
    mapH_ = map.h;
    place();
}

float MapCamera::fitScale() const {
    const float sc = ui_.scale;
    const float ww = static_cast<float>(mapW_) * kT;
    const float wh = static_cast<float>(mapH_) * kT;
    float s = std::min((area_.size.x - 6.f) * sc / ww, (area_.size.y - 6.f) * sc / wh);
    if (s >= 1.f) {
        const float fl = std::floor(s);
        if (fl / s >= 0.95f) s = fl;  // whole numbers keep the pixels crisp when it costs little room
    }
    return s;
}

void MapCamera::place() {
    const float sc = ui_.scale;
    const sf::FloatRect real{area_.position * sc, area_.size * sc};
    const float ww = static_cast<float>(mapW_) * kT;
    const float wh = static_cast<float>(mapH_) * kT;
    scale_ = fitScale() * zoom_;
    // Where the map fits it is centred; where it does not, the camera stops at its edges.
    auto along = [&](float start, float view, float world, float& cam) {
        const float half = view / 2.f / scale_;
        cam = half * 2.f >= world ? world / 2.f : std::clamp(cam, half, world - half);
        return std::round(start + view / 2.f - cam * scale_);
    };
    origin_ = {along(real.position.x, real.size.x, ww, center_.x), along(real.position.y, real.size.y, wh, center_.y)};
    // Which tiles that shows, and how finely to draw them.
    const auto tileAlong = [&](float px, float origin, int count) {
        return std::clamp(static_cast<int>(std::floor((px - origin) / scale_ / kT)), 0, count - 1);
    };
    const sf::Vector2f end = real.position + real.size;
    first_ = {tileAlong(real.position.x, origin_.x, mapW_), tileAlong(real.position.y, origin_.y, mapH_)};
    last_ = {tileAlong(end.x, origin_.x, mapW_), tileAlong(end.y, origin_.y, mapH_)};
    const float span = static_cast<float>(std::max(last_.x - first_.x, last_.y - first_.y) + 1) * kT;
    detail_ = scale_ * kT >= 12.f;
    if (!detail_) {
        canvas_ = scale_;
        return;
    }
    // Whole numbers keep the pixels crisp; very large views settle for less.
    const float most = std::min(4096.f, static_cast<float>(sf::Texture::getMaximumSize()));
    canvas_ = std::clamp(std::ceil(scale_ - 0.001f), 1.f, 3.f);
    while (canvas_ > 1.f && span * canvas_ > most) canvas_ -= 1.f;
    canvas_ = std::min(canvas_, most / span);
}

float MapCamera::normalZoom() const {
    const float fit = fitScale();
    return fit >= 0.6f ? 1.f : std::max(1.f, ui_.scale / 2.f) / fit;
}

float MapCamera::maxZoom() const { return std::max(5.f, 1.6f * std::max(1.f, ui_.scale) / fitScale()); }

void MapCamera::lookAt(P tile) {
    zoom_ = std::min(normalZoom(), maxZoom());
    if (tile != kNoPos) center_ = tileCenter(tile);
    place();
}

void MapCamera::bringIntoView(P p) {
    if (zoom_ <= 1.f || p == kNoPos) return;
    const float m = kT * scale_ / ui_.scale;  // a tile's margin around it
    const sf::FloatRect inner{area_.position + sf::Vector2f{m, m}, area_.size - sf::Vector2f{2.f * m, 2.f * m}};
    if (inner.contains(tileToUi(p))) return;
    center_ = tileCenter(p);
    place();
}

void MapCamera::setZoom(float zoom, sf::Vector2f about) {
    zoom = std::clamp(zoom, 1.f, maxZoom());
    if (zoom < 1.05f) zoom = 1.f;
    const sf::Vector2f px = about * ui_.scale;
    const sf::Vector2f world = (px - origin_) / scale_;
    zoom_ = zoom;
    scale_ = fitScale() * zoom_;
    const sf::Vector2f middle = area_.getCenter() * ui_.scale;
    center_ = world - (px - middle) / scale_;
    place();
}

void MapCamera::zoomBy(float factor) { zoomBy(factor, area_.getCenter()); }
void MapCamera::zoomBy(float factor, sf::Vector2f about) { setZoom(zoom_ * factor, about); }
void MapCamera::fit() { setZoom(1.f, area_.getCenter()); }

// Holding the left or middle button moves the map along with the mouse.
bool MapCamera::drag(const Input& in, bool mayGrab) {
    constexpr float kClickSlack = 5.f;  // UI units: a hand is never quite still while it clicks
    for (int b : {0, 2}) {
        if (!in.pressed[static_cast<size_t>(b)] || (dragButton_ >= 0 && in.down[static_cast<size_t>(dragButton_)])) continue;
        dragButton_ = mayGrab ? b : -1;
        dragged_ = false;
        dragFrom_ = in.pressPos[static_cast<size_t>(b)];
    }
    if (dragButton_ < 0) return true;
    const size_t held = static_cast<size_t>(dragButton_);
    if (!in.down[held] && !in.released[held]) {
        dragButton_ = -1;
        return true;
    }
    const sf::Vector2f way = in.mouse - dragFrom_;
    const bool starts = !dragged_ && way.length() >= kClickSlack;
    dragged_ = dragged_ || starts;
    if (!dragged_) return true;
    if (zoom_ <= 1.f) return !starts;  // nowhere to go
    center_ -= way * (ui_.scale / scale_);
    dragFrom_ = in.mouse;
    place();
    return true;
}

bool MapCamera::handleInput(const Input& in, bool mayGrab, float dt) {
    constexpr float kStep = 1.25f;
    auto either = [&](K a, K b) { return in.hit(a) || in.hit(b); };
    if (in.wheel != 0.f && area_.contains(in.mouse)) zoomBy(std::pow(kStep, in.wheel), in.mouse);
    if (either(K::Equal, K::Add)) zoomBy(kStep);
    if (either(K::Hyphen, K::Subtract)) zoomBy(1.f / kStep);
    if (either(K::Num0, K::Numpad0) || in.hit(K::Home)) fit();

    const bool dragWorked = drag(in, mayGrab);

    // The arrow keys and WASD scroll for as long as they are held.
    auto on = [&](K arrow, K letter) { return in.isHeld(arrow) || in.isHeld(letter) || either(arrow, letter) ? 1.f : 0.f; };
    const sf::Vector2f dir{on(K::Right, K::D) - on(K::Left, K::A), on(K::Down, K::S) - on(K::Up, K::W)};
    if (dir.x == 0.f && dir.y == 0.f) return dragWorked;
    if (zoom_ <= 1.f) return false;
    const float speed = in.shift ? 2000.f : 520.f;  // UI units a second
    center_ += dir * (speed * dt * ui_.scale / scale_);
    place();
    return true;
}

sf::Vector2f MapCamera::tileToUi(P p) const { return (origin_ + tileCenter(p) * scale_) / ui_.scale; }

P MapCamera::tileAt(sf::Vector2f mouse) const {
    if (!area_.contains(mouse)) return kNoPos;
    const sf::Vector2f w = (mouse * ui_.scale - origin_) / scale_;
    const P p{static_cast<int>(std::floor(w.x / kT)), static_cast<int>(std::floor(w.y / kT))};
    return p.x >= 0 && p.y >= 0 && p.x < mapW_ && p.y < mapH_ ? p : kNoPos;
}

bool MapCamera::inView(P p, int margin) const {
    return p.x >= first_.x - margin && p.y >= first_.y - margin && p.x <= last_.x + margin && p.y <= last_.y + margin;
}

}  // namespace im
