#include "ui/Ui.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace im {

bool Ui::init(const std::string& assetDir) {
    if (!font.openFromFile(assetDir + "/fonts/LiberationSans-Regular.ttf")) return false;
    if (!fontBold.openFromFile(assetDir + "/fonts/LiberationSans-Bold.ttf")) fontBold = font;
    font.setSmooth(false);
    fontBold.setSmooth(false);
    txt_ = std::make_unique<sf::Text>(font, "", 12);
    return true;
}

void Ui::begin(sf::RenderTarget& t, Input& input) {
    target = &t;
    in = &input;
    enabled = true;
    tip_.clear();
    buttons.clear();
    target->setView(view());
}

sf::Vector2f Ui::size() const {
    if (!target) return {0.f, 0.f};
    const sf::Vector2f px(target->getSize());
    return {px.x / scale, px.y / scale};
}

sf::View Ui::view() const { return sf::View(sf::FloatRect({0.f, 0.f}, size())); }

void Ui::end() {
    if (tip_.empty() || !in) return;
    const auto lines = wrap(tip_, 260.f, 11);
    float w = 0.f;
    for (const auto& l : lines) w = std::max(w, textWidth(l, 11));
    const float h = static_cast<float>(lines.size()) * 13.f + 6.f;
    target->setView(view());
    const sf::Vector2f size = this->size();
    float x = in->mouse.x + 12.f;
    float y = in->mouse.y + 16.f;
    if (x + w + 8.f > size.x) x = size.x - w - 10.f;
    if (y + h > size.y) y = in->mouse.y - h - 4.f;
    rect({{x, y}, {w + 8.f, h}}, pal::Tip);
    frame({{x, y}, {w + 8.f, h}}, pal::Dark);
    for (size_t i = 0; i < lines.size(); ++i) text(lines[i], x + 4.f, y + 2.f + static_cast<float>(i) * 13.f, 11);
}

void Ui::rect(sf::FloatRect r, sf::Color c) {
    shape_.setPosition(r.position);
    shape_.setSize(r.size);
    shape_.setFillColor(c);
    shape_.setOutlineThickness(0.f);
    target->draw(shape_);
}

void Ui::frame(sf::FloatRect r, sf::Color c, float th) {
    rect({r.position, {r.size.x, th}}, c);
    rect({{r.position.x, r.position.y + r.size.y - th}, {r.size.x, th}}, c);
    rect({r.position, {th, r.size.y}}, c);
    rect({{r.position.x + r.size.x - th, r.position.y}, {th, r.size.y}}, c);
}

void Ui::bevel(sf::FloatRect r, bool raised, sf::Color face) {
    rect(r, face);
    const float x = r.position.x, y = r.position.y, w = r.size.x, h = r.size.y;
    const sf::Color o1 = raised ? pal::Light : pal::Dark;
    const sf::Color o2 = raised ? pal::Dark : pal::Light;
    const sf::Color i1 = raised ? pal::Hi : pal::Shadow;
    const sf::Color i2 = raised ? pal::Shadow : pal::Hi;
    rect({{x, y}, {w, 1}}, o1);
    rect({{x, y}, {1, h}}, o1);
    rect({{x, y + h - 1}, {w, 1}}, o2);
    rect({{x + w - 1, y}, {1, h}}, o2);
    rect({{x + 1, y + 1}, {w - 2, 1}}, i1);
    rect({{x + 1, y + 1}, {1, h - 2}}, i1);
    rect({{x + 1, y + h - 2}, {w - 2, 1}}, i2);
    rect({{x + w - 2, y + 1}, {1, h - 2}}, i2);
}

void Ui::sunken(sf::FloatRect r, sf::Color face) {
    const float x = r.position.x, y = r.position.y, w = r.size.x, h = r.size.y;
    rect(r, face);
    rect({{x, y}, {w, 1}}, pal::Shadow);
    rect({{x, y}, {1, h}}, pal::Shadow);
    rect({{x + 1, y + 1}, {w - 2, 1}}, pal::Dark);
    rect({{x + 1, y + 1}, {1, h - 2}}, pal::Dark);
    rect({{x, y + h - 1}, {w, 1}}, pal::Light);
    rect({{x + w - 1, y}, {1, h}}, pal::Light);
    rect({{x + 1, y + h - 2}, {w - 2, 1}}, pal::Hi);
    rect({{x + w - 2, y + 1}, {1, h - 2}}, pal::Hi);
}

void Ui::groupBox(sf::FloatRect r, const std::string& title) {
    const float x = r.position.x, y = r.position.y + 6.f, w = r.size.x, h = r.size.y - 6.f;
    frame({{x, y}, {w, h}}, pal::Shadow);
    frame({{x + 1, y + 1}, {w, h}}, pal::Light);
    if (!title.empty()) {
        const float tw = textWidth(title, 11, true);
        rect({{x + 6, r.position.y}, {tw + 6, 13}}, pal::Face);
        text(title, x + 9, r.position.y - 1, 11, pal::Text, Align::Left, true);
    }
}

void Ui::gradient(sf::FloatRect r, sf::Color left, sf::Color right) {
    const sf::Vertex v[6] = {
        {r.position, left, {}},
        {{r.position.x + r.size.x, r.position.y}, right, {}},
        {{r.position.x, r.position.y + r.size.y}, left, {}},
        {{r.position.x + r.size.x, r.position.y}, right, {}},
        {{r.position.x + r.size.x, r.position.y + r.size.y}, right, {}},
        {{r.position.x, r.position.y + r.size.y}, left, {}},
    };
    target->draw(v, 6, sf::PrimitiveType::Triangles);
}

// Text is rasterised at the real pixel size and scaled back down, so it stays sharp when the UI is scaled up.
float Ui::textWidth(const std::string& s, unsigned size, bool bold) {
    txt_->setFont(bold ? fontBold : font);
    txt_->setCharacterSize(std::max(1u, static_cast<unsigned>(std::lround(static_cast<float>(size) * scale))));
    txt_->setScale({1.f / scale, 1.f / scale});
    txt_->setString(sf::String::fromUtf8(s.begin(), s.end()));
    const sf::FloatRect b = txt_->getLocalBounds();
    return (b.position.x + b.size.x) / scale;
}

float Ui::text(const std::string& s, float x, float y, unsigned size, sf::Color c, Align a, bool bold, float outline) {
    const float w = textWidth(s, size, bold);
    float px = x;
    if (a == Align::Center) px = x - w / 2.f;
    else if (a == Align::Right) px = x - w;
    txt_->setFillColor(c);
    txt_->setOutlineThickness(outline * scale);
    txt_->setOutlineColor(sf::Color(0, 0, 0, 220));
    txt_->setPosition({std::round(px * scale) / scale, std::round(y * scale) / scale});
    target->draw(*txt_);
    txt_->setOutlineThickness(0.f);
    return w;
}

std::vector<std::string> Ui::wrap(const std::string& s, float width, unsigned size) {
    const auto key = std::make_tuple(s, width, size, scale);
    if (const auto it = wrapped_.find(key); it != wrapped_.end()) return it->second;
    std::vector<std::string> out;
    std::istringstream para(s);
    std::string paragraph;
    while (std::getline(para, paragraph)) {
        std::istringstream words(paragraph);
        std::string word, line;
        while (words >> word) {
            const std::string cand = line.empty() ? word : line + " " + word;
            if (!line.empty() && textWidth(cand, size) > width) {
                out.push_back(line);
                line = word;
            } else {
                line = cand;
            }
        }
        out.push_back(line);
    }
    if (wrapped_.size() > 400) wrapped_.clear();
    wrapped_[key] = out;
    return out;
}

void Ui::sprite(const sf::Texture& tex, sf::IntRect src, sf::Vector2f pos, float scale, sf::Color tint) {
    sf::Sprite sp(tex, src);
    sp.setPosition({std::round(pos.x), std::round(pos.y)});
    sp.setScale({scale, scale});
    sp.setColor(tint);
    target->draw(sp);
}

bool Ui::hover(sf::FloatRect r) const { return enabled && in && r.contains(in->mouse); }

bool Ui::clicked(sf::FloatRect r, int b) const {
    if (!enabled || !in) return false;
    const size_t i = static_cast<size_t>(b);
    return in->released[i] && r.contains(in->mouse) && r.contains(in->pressPos[i]);
}

void Ui::scrollbar(sf::FloatRect r, int total, int visible, int& first) {
    const int maxFirst = std::max(0, total - visible);
    first = std::clamp(first, 0, maxFirst);
    const bool can = maxFirst > 0;
    const float w = r.size.x;
    const sf::FloatRect up{r.position, {w, w}};
    const sf::FloatRect down{{r.position.x, r.position.y + r.size.y - w}, {w, w}};
    const sf::FloatRect track{{r.position.x, r.position.y + w}, {w, std::max(0.f, r.size.y - 2.f * w)}};
    rect(track, sf::Color(222, 222, 222));
    auto arrow = [&](sf::FloatRect b, bool upward, const char* name, int delta) {
        buttons.push_back({name, b, enabled && can});
        const bool pressing = enabled && can && in && in->down[0] && b.contains(in->mouse) && b.contains(in->pressPos[0]);
        bevel(b, !pressing);
        const sf::Vector2f c = b.getCenter() + (pressing ? sf::Vector2f{1.f, 1.f} : sf::Vector2f{0.f, 0.f});
        const float s = std::max(2.f, w * 0.2f);
        const float dir = upward ? -1.f : 1.f;
        const sf::Color col = can ? pal::Text : pal::Grey;
        sf::VertexArray tri(sf::PrimitiveType::Triangles, 3);
        tri[0] = sf::Vertex{c + sf::Vector2f{-s * 1.5f, -dir * s * 0.75f}, col};
        tri[1] = sf::Vertex{c + sf::Vector2f{s * 1.5f, -dir * s * 0.75f}, col};
        tri[2] = sf::Vertex{c + sf::Vector2f{0.f, dir * s * 0.75f}, col};
        target->draw(tri);
        if (can && clicked(b)) first = std::clamp(first + delta, 0, maxFirst);
    };
    arrow(up, true, "Scroll up", -1);
    arrow(down, false, "Scroll down", 1);
    if (!can || track.size.y < 4.f) return;
    const float thumb = std::max(10.f, track.size.y * static_cast<float>(visible) / static_cast<float>(total));
    const float span = track.size.y - thumb;
    if (enabled && in && in->down[0] && track.contains(in->pressPos[0])) {
        const float f = std::clamp((in->mouse.y - track.position.y - thumb / 2.f) / std::max(1.f, span), 0.f, 1.f);
        first = static_cast<int>(std::lround(f * static_cast<float>(maxFirst)));
    }
    const float ty = track.position.y + span * static_cast<float>(first) / static_cast<float>(maxFirst);
    bevel({{track.position.x, ty}, {w, thumb}}, true);
}

bool Ui::button(sf::FloatRect r, const std::string& label, bool en, bool latched) {
    buttons.push_back({label, r, enabled && en});
    const bool pressing = enabled && en && in && in->down[0] && r.contains(in->mouse) && r.contains(in->pressPos[0]);
    bevel(r, !(pressing || latched));
    const float off = (pressing || latched) ? 1.f : 0.f;
    const unsigned size = r.size.y >= 22.f ? 13u : 11u;
    const float ty = r.position.y + (r.size.y - static_cast<float>(size)) / 2.f - 2.f + off;
    const float cx = r.position.x + r.size.x / 2.f + off;
    if (en) {
        text(label, cx, ty, size, pal::Text, Align::Center, r.size.y >= 22.f);
    } else {
        text(label, cx + 1, ty + 1, size, pal::Light, Align::Center, r.size.y >= 22.f);
        text(label, cx, ty, size, pal::Grey, Align::Center, r.size.y >= 22.f);
    }
    return en && clicked(r);
}

sf::FloatRect Ui::window(sf::FloatRect r, const std::string& title, bool* closeClicked) {
    r.position.x = std::round(r.position.x);
    r.position.y = std::round(r.position.y);
    // Drop shadow, frame, title bar.
    rect({{r.position.x + 4, r.position.y + 4}, r.size}, sf::Color(0, 0, 0, 90));
    bevel(r, true);
    const sf::FloatRect bar{{r.position.x + 3, r.position.y + 3}, {r.size.x - 6, 18}};
    gradient(bar, pal::Title1, pal::Title2);
    text(title, bar.position.x + 5, bar.position.y + 1, 12, pal::Light, Align::Left, true);
    if (closeClicked) {
        const sf::FloatRect xb{{bar.position.x + bar.size.x - 18, bar.position.y + 2}, {16, 14}};
        *closeClicked = button(xb, "x");
    }
    return {{r.position.x + 4, r.position.y + 24}, {r.size.x - 8, r.size.y - 28}};
}

void Ui::progress(sf::FloatRect r, float frac, sf::Color c) {
    sunken(r, sf::Color::White);
    frac = std::clamp(frac, 0.f, 1.f);
    rect({{r.position.x + 2, r.position.y + 2}, {(r.size.x - 4) * frac, r.size.y - 4}}, c);
}

void Ui::tooltip(const std::string& s) { tip_ = s; }

float autoScale(sf::Vector2u px) { return (px.x / 2u >= 800u && px.y / 2u >= 450u) ? 2.f : 1.f; }

}  // namespace im
