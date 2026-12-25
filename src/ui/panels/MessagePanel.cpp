#include "ui/panels/MessagePanel.hpp"

#include <algorithm>
#include <vector>

#include "ui/GameScreen.hpp"
#include "ui/GameScreenShared.hpp"
#include "ui/UnitText.hpp"

namespace im {

using namespace screen;

void MessagePanel::draw(sf::FloatRect lb) {
    const Game& g = game();
    ui_.sunken(lb, sf::Color::White);
    struct Line {
        std::string text;
        sf::Color color;
        P where;
        bool first;
    };
    std::vector<Line> lines;
    int counted = 0;
    for (auto it = g.log.rbegin(); it != g.log.rend() && counted < 40; ++it) {
        if (it->player >= 0 && it->player != viewer()) continue;
        ++counted;
        const auto wrapped = ui_.wrap(it->text, lb.size.x - 10.f, 11);
        for (size_t k = wrapped.size(); k-- > 0;) lines.push_back({wrapped[k], msgColor(it->kind), it->where, k == 0});
    }
    std::reverse(lines.begin(), lines.end());
    const int visible = static_cast<int>((lb.size.y - 4.f) / 12.f);
    if (ui_.hover(lb) && input().wheel != 0.f) scroll_ += input().wheel > 0 ? 2 : -2;
    scroll_ = std::clamp(scroll_, 0, std::max(0, static_cast<int>(lines.size()) - visible));
    const int end = static_cast<int>(lines.size()) - scroll_;
    const int start = std::max(0, end - visible);
    float ly = lb.position.y + 2.f;
    for (int i = start; i < end; ++i) {
        const Line& l = lines[static_cast<size_t>(i)];
        const sf::FloatRect r{{lb.position.x + 2.f, ly}, {lb.size.x - 4.f, 12.f}};
        if (l.where != kNoPos && ui_.hover(r)) {
            ui_.rect(r, sf::Color(220, 230, 255));
            if (ui_.clicked(r)) {
                screen_.ping(l.where);
            }
        }
        ui_.text(l.text, lb.position.x + (l.first ? 4.f : 10.f), ly - 1.f, 11, l.color);
        ly += 12.f;
    }
}

}  // namespace im
