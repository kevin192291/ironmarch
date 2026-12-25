#include "ui/map/MapCanvas.hpp"

#include <algorithm>
#include <cmath>

#include "ui/GameScreenShared.hpp"
#include "ui/MapRender.hpp"
#include "ui/map/MapCamera.hpp"

namespace im {

using namespace screen;

MapCanvas::MapCanvas(const Art& art, const MapCamera& camera, const sf::Font& font) : art_(art), camera_(camera), text_(font, "", 12) {}

bool MapCanvas::begin() {
    const float scale = camera_.canvasScale();
    const sf::Vector2f span = at(camera_.lastTile() + P{1, 1}) - at(camera_.firstTile());
    const sf::Vector2u need{static_cast<unsigned>(std::ceil(span.x * scale)), static_cast<unsigned>(std::ceil(span.y * scale))};
    if (!picture_ || picture_->getSize().x < need.x || picture_->getSize().y < need.y) {
        // A little to spare, so scrolling and zooming do not need a new one each time.
        auto larger = std::make_unique<sf::RenderTexture>();
        const sf::Vector2u have = picture_ ? picture_->getSize() : sf::Vector2u{0u, 0u};
        if (!larger->resize({std::max(have.x, need.x + 128u), std::max(have.y, need.y + 128u)})) {
            picture_.reset();
            return false;
        }
        picture_ = std::move(larger);
    }
    picture_->setView(sf::View(sf::FloatRect(at(camera_.firstTile()), sf::Vector2f(picture_->getSize()) / scale)));
    picture_->clear(kOcean);
    return true;
}

void MapCanvas::draw(const Batch& batch) { picture_->draw(batch, &art_.atlas); }

void MapCanvas::copyTo(sf::RenderTarget& target) const {
    const float scale = camera_.canvasScale();
    const float s = camera_.scale() / scale;
    sf::Texture& tex = const_cast<sf::Texture&>(picture_->getTexture());
    tex.setSmooth(std::abs(s - 1.f) > 0.001f);
    const sf::Vector2f span = at(camera_.lastTile() + P{1, 1}) - at(camera_.firstTile());
    sf::Sprite sp(tex, sf::IntRect({0, 0}, {static_cast<int>(std::lround(span.x * scale)), static_cast<int>(std::lround(span.y * scale))}));
    const sf::Vector2f corner = camera_.origin() + at(camera_.firstTile()) * camera_.scale();
    sp.setPosition({std::round(corner.x), std::round(corner.y)});
    sp.setScale({s, s});
    target.draw(sp);
}

bool MapCanvas::showsDetail() const { return camera_.showsDetail(); }
float MapCanvas::pixel() const { return std::max(1.f, 1.f / camera_.canvasScale()); }

void MapCanvas::fill(Batch& batch, sf::FloatRect r, sf::Color c) const { addSolid(batch, art_, r, c); }

void MapCanvas::frameTile(Batch& batch, P tile, sf::Color c, float thickness) const {
    // In the overview a tile is only a few pixels: the frame goes around it.
    const float side = showsDetail() ? kT : std::max(kT, 11.f * pixel());
    if (!showsDetail()) thickness = 2.f * pixel();
    const sf::Vector2f a = tileCenter(tile) - sf::Vector2f{side / 2.f, side / 2.f};
    fill(batch, {a, {side, thickness}}, c);
    fill(batch, {{a.x, a.y + side - thickness}, {side, thickness}}, c);
    fill(batch, {a, {thickness, side}}, c);
    fill(batch, {{a.x + side - thickness, a.y}, {thickness, side}}, c);
}

void MapCanvas::line(Batch& batch, sf::Vector2f a, sf::Vector2f b, float thickness, sf::Color c) const {
    const sf::Vector2f d = b - a;
    const float len = std::hypot(d.x, d.y);
    if (len < 0.01f) return;
    const sf::Vector2f n{-d.y / len * thickness / 2.f, d.x / len * thickness / 2.f};
    const sf::IntRect w = art_.white();
    const sf::Vector2f uv{static_cast<float>(w.position.x) + 0.5f, static_cast<float>(w.position.y) + 0.5f};
    const sf::Vertex v[4] = {{a + n, c, uv}, {b + n, c, uv}, {b - n, c, uv}, {a - n, c, uv}};
    for (int i : {0, 1, 2, 0, 2, 3}) batch.append(v[i]);
}

void MapCanvas::fillAround(Batch& batch, P lo, P hi, sf::Color c) const {
    const sf::Vector2f a = at(camera_.firstTile()), d = at(camera_.lastTile() + P{1, 1});
    const sf::Vector2f p{std::clamp(at(lo).x, a.x, d.x), std::clamp(at(lo).y, a.y, d.y)};
    const sf::Vector2f q{std::clamp(at(hi + P{1, 1}).x, a.x, d.x), std::clamp(at(hi + P{1, 1}).y, a.y, d.y)};
    fill(batch, {a, {d.x - a.x, p.y - a.y}}, c);
    fill(batch, {{a.x, q.y}, {d.x - a.x, d.y - q.y}}, c);
    fill(batch, {{a.x, p.y}, {p.x - a.x, q.y - p.y}}, c);
    fill(batch, {{q.x, p.y}, {d.x - q.x, q.y - p.y}}, c);
}

void MapCanvas::outline(Batch& batch, P tile, int side, sf::Color c) const {
    const sf::Vector2f a = at(tile);
    switch (side) {
        case 0: fill(batch, {a, {kT, 2.f}}, c); break;
        case 1: fill(batch, {{a.x + kT - 2.f, a.y}, {2.f, kT}}, c); break;
        case 2: fill(batch, {{a.x, a.y + kT - 2.f}, {kT, 2.f}}, c); break;
        default: fill(batch, {a, {2.f, kT}}, c); break;
    }
}

void MapCanvas::crosshair(Batch& batch, sf::Vector2f c, float r, sf::Color col) const {
    for (int pass = 0; pass < 2; ++pass) {  // a dark outline, then the colour
        const float th = pass == 0 ? 3.5f : 1.6f;
        const sf::Color k = pass == 0 ? sf::Color(0, 0, 0, 170) : col;
        constexpr int kSeg = 20;
        for (int i = 0; i < kSeg; ++i) {
            const float a0 = 6.2831853f * static_cast<float>(i) / kSeg;
            const float a1 = 6.2831853f * static_cast<float>(i + 1) / kSeg;
            line(batch, c + sf::Vector2f{std::cos(a0), std::sin(a0)} * r, c + sf::Vector2f{std::cos(a1), std::sin(a1)} * r, th, k);
        }
        const float in = r * 0.45f, out = r + 4.f;
        line(batch, c + sf::Vector2f{-out, 0.f}, c + sf::Vector2f{-in, 0.f}, th, k);
        line(batch, c + sf::Vector2f{in, 0.f}, c + sf::Vector2f{out, 0.f}, th, k);
        line(batch, c + sf::Vector2f{0.f, -out}, c + sf::Vector2f{0.f, -in}, th, k);
        line(batch, c + sf::Vector2f{0.f, in}, c + sf::Vector2f{0.f, out}, th, k);
    }
    fill(batch, {c - sf::Vector2f{1.f, 1.f}, {2.f, 2.f}}, col);
}

void MapCanvas::text(const std::string& s, sf::Vector2f pos, unsigned size, sf::Color c, bool center, float outline) {
    const float k = camera_.canvasScale();
    text_.setString(sf::String::fromUtf8(s.begin(), s.end()));
    text_.setCharacterSize(std::max(1u, static_cast<unsigned>(std::lround(static_cast<float>(size) * k))));
    text_.setFillColor(c);
    text_.setOutlineColor(sf::Color(0, 0, 0, c.a));
    text_.setOutlineThickness(outline * k);
    text_.setScale({1.f / k, 1.f / k});
    const sf::FloatRect b = text_.getLocalBounds();
    float x = pos.x;
    if (center) x -= (b.position.x + b.size.x / 2.f) / k;
    text_.setPosition({std::round(x), std::round(pos.y)});
    picture_->draw(text_);
}

void MapCanvas::letter(const std::string& s, sf::Vector2f middle, float size, sf::Color c) {
    const float k = camera_.canvasScale();
    text_.setString(s);
    text_.setCharacterSize(static_cast<unsigned>(std::lround(size * k)));
    text_.setFillColor(c);
    text_.setOutlineThickness(0.f);
    text_.setScale({1.f / k, 1.f / k});
    const sf::FloatRect b = text_.getLocalBounds();
    text_.setPosition(middle - (b.position + b.size / 2.f) / k);
    picture_->draw(text_);
}

}  // namespace im
