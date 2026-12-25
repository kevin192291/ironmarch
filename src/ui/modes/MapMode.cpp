#include "ui/modes/MapMode.hpp"

#include <algorithm>
#include <cmath>

#include "ui/GameScreen.hpp"
#include "ui/GameScreenShared.hpp"
#include "ui/MapRender.hpp"

namespace im {

using namespace screen;

bool MapMode::isTarget(P tile) const {
    const std::vector<P>& targets = screen_.reach().targets;
    return std::find(targets.begin(), targets.end(), tile) != targets.end();
}

void MapMode::drawReach(MapCanvas& canvas, Batch& batch) const {
    const Unit& su = *selected();
    const MoveMap& moves = screen_.reach().moves;
    // Everything the unit cannot reach this turn is dimmed, so the blue area stands out.
    const sf::Color dim(0, 0, 20, 85);
    canvas.fillAround(batch, moves.corner, moves.corner + P{moves.w - 1, moves.h - 1}, dim);
    for (size_t i = 0; i < moves.stop.size(); ++i) {
        const P p = moves.tile(i);
        if (moves.stop[i] || p == su.pos() || isTarget(p)) continue;
        canvas.fill(batch, {at(p), {kT, kT}}, dim);
    }
    const float pulse = 0.5f + 0.5f * std::sin(time() * 4.f);
    for (P p : moves.stops()) {
        canvas.fill(batch, {at(p), {kT, kT}}, sf::Color(60, 150, 255, static_cast<uint8_t>(110 + 30 * pulse)));
        for (int d = 0; d < 4; ++d) {
            const P q = p + kDirs4[d];
            if (!moves.canStop(q) && q != su.pos()) canvas.outline(batch, p, d, sf::Color(210, 240, 255, 255));
        }
    }
    for (P t : screen_.reach().targets) {
        canvas.fill(batch, {at(t), {kT, kT}}, sf::Color(240, 40, 30, 130));
        canvas.frameTile(batch, t, sf::Color(255, 90, 70, 255), 2.f);
        addQuad(batch, at(t) + sf::Vector2f{8.f, 8.f}, {16.f, 16.f}, art_.icon(Icon::Attack), sf::Color(255, 255, 255, 220));
    }
    const P hover = screen_.hover();
    if (hover == kNoPos) return;
    std::vector<P> route;
    if (moves.canStop(hover)) {
        route = moves.path(hover);
    } else if (isTarget(hover)) {
        const P spot = game().attackSpot(su, hover, moves);
        if (spot != kNoPos && spot != su.pos()) route = moves.path(spot);
    }
    if (route.empty()) return;
    // A thick yellow line from the unit to the destination, with a dark edge.
    const sf::Color yellow(255, 226, 70);
    auto draw = [&](float r, sf::Color c) {
        for (size_t k = 0; k + 1 < route.size(); ++k) {
            const sf::Vector2f a = tileCenter(route[k]);
            const sf::Vector2f b = tileCenter(route[k + 1]);
            const sf::Vector2f lo{std::min(a.x, b.x), std::min(a.y, b.y)};
            const sf::Vector2f hi{std::max(a.x, b.x), std::max(a.y, b.y)};
            canvas.fill(batch, {{lo.x - r, lo.y - r}, {hi.x - lo.x + 2.f * r, hi.y - lo.y + 2.f * r}}, c);
        }
    };
    draw(3.f, sf::Color(40, 30, 0, 200));
    draw(2.f, yellow);
    const sf::Vector2f e = tileCenter(route.back());
    canvas.fill(batch, {{e.x - 6.f, e.y - 6.f}, {12.f, 12.f}}, sf::Color(40, 30, 0, 220));
    canvas.fill(batch, {{e.x - 5.f, e.y - 5.f}, {10.f, 10.f}}, yellow);
}

std::string MapMode::attackHint(P hover) const {
    if (hover == kNoPos || !isTarget(hover)) return "";
    const Game& g = game();
    const Unit& su = *selected();
    const P spot = g.attackSpot(su, hover, screen_.reach().moves);
    const Unit* enemy = spot != kNoPos ? g.defenderAt(su, spot, hover) : nullptr;
    if (!enemy) return "";
    const AttackPreview pv = g.preview(su, spot, *enemy);
    std::string tip = "Attack the " + g.player(enemy->owner()).adjective() + " " + enemy->name() + ":\n";
    tip += pv.kills ? "it is destroyed (" + std::to_string(pv.dmg) + " damage)." : "it loses " + std::to_string(pv.dmg) + " HP.";
    if (pv.counter > 0) tip += "\nIt strikes back: you lose " + std::to_string(pv.counter) + " HP" + (pv.dies ? " and are destroyed!" : ".");
    else if (!pv.kills) tip += "\nIt cannot strike back.";
    ui_.tooltip(tip);
    std::string hint = (su.maxRange() > 1 ? "Click to fire. " : "Click to attack. ") + tip;
    std::replace(hint.begin(), hint.end(), '\n', ' ');
    return hint;
}

}  // namespace im
