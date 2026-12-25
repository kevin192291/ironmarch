#include "ui/modes/AimMode.hpp"

#include <algorithm>
#include <cmath>

#include "ui/GameScreen.hpp"
#include "ui/GameScreenShared.hpp"
#include "ui/UnitOrders.hpp"
#include "ui/UnitText.hpp"

namespace im {

using namespace screen;

void AimMode::click(P t) {
    const Unit& su = *selected();
    const Unit* there = game().unitAt(t, viewer());
    if (isTarget(t)) {
        if (together_) screen_.orders().volley(t);
        else screen_.orders().attack(t);
    } else if (t == su.pos()) {  // clicking the unit itself, or another of yours, leaves the mode
        cancel();
        setStatus("Back to moving: click a blue tile.");
    } else if (there && there->owner() == viewer() && !game().cityAt(t)) {
        if (game().canAct(*there)) screen_.select(there->id());
    } else if (inZone(t)) {
        refuse("No enemy there. Aim at an enemy marked with a crosshair.");
    } else {
        refuse("Out of range: the " + su.name() + " can only hit inside the shaded area.");
    }
}

bool AimMode::cancel() {
    screen_.orders().stopAiming();
    return true;
}

void AimMode::refresh(const Unit& unit) {
    if (screen_.reach().squad.size() < 2) together_ = false;
    computeZone(unit);
}

bool AimMode::inZone(P p) const {
    const P q = p - corner_;
    if (q.x < 0 || q.y < 0 || q.x >= width_) return false;
    const size_t i = static_cast<size_t>(q.y * width_ + q.x);
    return i < zone_.size() && zone_[i];
}

void AimMode::computeZone(const Unit& u) {
    const Map& m = game().map;
    const Unit& info = unitKind(u.type());
    const MoveMap& moves = screen_.reach().moves;
    const int reach = std::max(0, u.movesLeft()) + info.maxRange() + 1;
    corner_ = u.pos() - P{reach, reach};
    width_ = 2 * reach + 1;
    zone_.assign(static_cast<size_t>(width_ * width_), 0);
    if (info.attack() <= 0) return;
    auto set = [&](P p) {
        const P q = p - corner_;
        if (m.inBounds(p) && q.x >= 0 && q.y >= 0 && q.x < width_ && q.y < width_) zone_[static_cast<size_t>(q.y * width_ + q.x)] = 1;
    };
    if (info.isRanged()) {
        // A round area around where they stand; guns cannot fire after moving, AA Tanks can.
        if (info.isGun() && u.hasMoved()) return;
        auto cover = [&](P s) {
            const int r = info.maxRange() + 1;
            for (int y = s.y - r; y <= s.y + r; ++y)
                for (int x = s.x - r; x <= s.x + r; ++x)
                    if (u.canHit(s, {x, y})) set({x, y});
        };
        cover(u.pos());
        if (!info.isGun())
            for (P p : moves.stops()) cover(p);
        return;
    }
    // Everyone else hits the tiles next to anywhere it can still get to.
    auto mark = [&](P s) {
        for (const P d : kDirs4)
            if (m.moveCost(s + d, MC_Foot) < kImpassable && s + d != u.pos()) set(s + d);
    };
    mark(u.pos());
    for (P p : moves.stops()) mark(p);
}

std::string AimMode::hint(P hover) {
    const Unit& su = *selected();
    const std::string back = " Esc or right-click: back to moving.";
    if (hover == kNoPos) {
        const int n = static_cast<int>(screen_.reach().squad.size());
        if (!together_) return su.name() + " is aiming: click an enemy with a crosshair." + back;
        return "All " + std::to_string(n) + " " + plural(su.type(), n) + " are aiming together: click an enemy with a crosshair. F: one at a time. Esc: back to moving.";
    }
    if (std::string attack = together_ ? volleyHint(hover) : attackHint(hover); !attack.empty()) return attack;
    if (hover == su.pos()) return "Click to stop aiming and go back to moving.";
    if (inZone(hover)) return "In range, but there is no enemy here to hit.";
    return "Out of range. The " + su.name() + " can only hit inside the shaded area.";
}

std::string AimMode::volleyHint(P hover) const {
    const Game& g = game();
    const Unit& su = *selected();
    const P spot = g.attackSpot(su, hover, screen_.reach().moves);
    const Unit* enemy = spot != kNoPos ? g.defenderAt(su, spot, hover) : nullptr;
    if (!enemy || !isTarget(hover)) return "";
    // Work the whole volley out on a copy of the board.
    const VolleyResult r = g.previewVolley(su.id(), hover);
    const auto num = [](int v) { return std::to_string(v); };
    const std::string whose = g.player(enemy->owner()).adjective();
    const int n = static_cast<int>(screen_.reach().squad.size());
    const int there = r.left + r.destroyed;
    const bool gun = su.isRanged();
    std::string tip = "All " + num(n) + " " + plural(su.type(), n) + (gun ? " fire at " : " attack ") +
                      (there > 1 ? "the " + num(there) + " " + whose + " units here" : "the " + whose + " " + enemy->name()) + ":\n";
    if (r.left == 0)
        tip += (there > 1 ? "all destroyed by " : "destroyed by ") + num(r.shots) + (gun ? " shots" : " attacks") +
               (r.shots < r.squad ? ", " + num(r.squad - r.shots) + " stay ready." : ".");
    else
        tip += num(r.shots) + (gun ? " shots: " : " attacks: ") +
               (r.destroyed > 0 ? num(r.destroyed) + " destroyed, " + num(r.left) + " left." : "it is left with " + num(r.hpLeft) + " HP.");
    if (r.lost > 0) tip += "\nCounter-attacks destroy " + num(r.lost) + " of yours.";
    else if (r.taken > 0) tip += "\nCounter-attacks cost you " + num(r.taken) + " HP in all.";
    else if (su.isGun()) tip += "\nGuns cannot be hit back.";
    ui_.tooltip(tip);
    std::string hint = "Click to attack together. " + tip;
    std::replace(hint.begin(), hint.end(), '\n', ' ');
    return hint;
}

void AimMode::drawRanges(MapCanvas& canvas, Batch& below, Batch& above) {
    if (zone_.empty()) return;
    const Unit& su = *selected();
    const float pulse = 0.5f + 0.5f * std::sin(time() * 4.f);
    const sf::Color dim(0, 0, 20, 135);
    canvas.fillAround(below, corner_, corner_ + P{width_ - 1, width_ - 1}, dim);
    for (int i = 0; i < width_ * width_; ++i) {
        const P p = corner_ + P{i % width_, i / width_};
        if (p == su.pos() || !game().map.inBounds(p)) continue;
        if (!inZone(p)) {
            canvas.fill(below, {at(p), {kT, kT}}, dim);
            continue;
        }
        canvas.fill(below, {at(p), {kT, kT}}, sf::Color(255, 130, 40, static_cast<uint8_t>(55 + 25 * pulse)));
        for (int d = 0; d < 4; ++d)
            if (!inZone(p + kDirs4[d])) canvas.outline(below, p, d, sf::Color(255, 190, 90, 255));
    }
    const sf::Color yellow(255, 226, 70);
    canvas.frameTile(below, su.pos(), yellow, 2.f);
    const P hover = screen_.hover();
    for (P t : screen_.reach().targets) {
        canvas.fill(below, {at(t), {kT, kT}}, sf::Color(240, 40, 30, 110));
        if (t != hover) canvas.crosshair(above, tileCenter(t), 10.f, sf::Color(255, 90, 70));
    }
    if (hover == kNoPos) return;
    if (!isTarget(hover)) {
        canvas.crosshair(above, tileCenter(hover), 12.f, inZone(hover) ? sf::Color(255, 230, 200) : sf::Color(150, 150, 150));
        return;
    }
    const MoveMap& moves = screen_.reach().moves;
    const P spot = game().attackSpot(su, hover, moves);
    if (su.isRanged() && spot == su.pos()) {
        drawTrajectory(canvas, above, su.pos(), hover);
    } else if (spot != kNoPos && spot != su.pos()) {
        const std::vector<P> route = moves.path(spot);  // it walks there first
        for (size_t k = 0; k + 1 < route.size(); ++k) canvas.line(below, tileCenter(route[k]), tileCenter(route[k + 1]), 5.f, sf::Color(40, 30, 0, 200));
        for (size_t k = 0; k + 1 < route.size(); ++k) canvas.line(below, tileCenter(route[k]), tileCenter(route[k + 1]), 3.f, yellow);
    }
    canvas.crosshair(above, tileCenter(hover), 14.f + 1.5f * std::sin(time() * 8.f), sf::Color(255, 40, 30));
}

void AimMode::drawTrajectory(MapCanvas& canvas, Batch& batch, P from, P to) const {
    // Where the shell will fly: a dashed arc whose dashes march towards the target.
    const sf::Vector2f a = tileCenter(from), b = tileCenter(to);
    const int segs = std::max(12, static_cast<int>(std::hypot(b.x - a.x, b.y - a.y) / 5.f));
    const float phase = std::fmod(time() * 1.5f, 1.f);
    for (int pass = 0; pass < 2; ++pass)
        for (int k = 0; k < segs; ++k) {
            const float s0 = static_cast<float>(k) / static_cast<float>(segs);
            const float s1 = static_cast<float>(k + 1) / static_cast<float>(segs);
            if (std::fmod(s0 * static_cast<float>(segs) / 3.f - phase + 10.f, 1.f) > 0.6f) continue;
            if (s0 < 0.08f || s1 > 0.94f) continue;
            canvas.line(batch, arcPoint(a, b, s0), arcPoint(a, b, s1), pass == 0 ? 5.f : 2.5f, pass == 0 ? sf::Color(40, 30, 0, 200) : sf::Color(255, 226, 70));
        }
}

void AimMode::drawLabels(MapCanvas& canvas) {
    const Unit* su = selected();
    if (!su || !canCommand() || !together_ || !canvas.showsDetail()) return;
    // The whole squad is aiming: say so over its tile.
    const float bob = std::sin(time() * 5.f) * 1.5f;
    canvas.text("ALL " + std::to_string(screen_.reach().squad.size()), at(su->pos()) + sf::Vector2f{kT / 2.f, -9.f + bob}, 10, sf::Color(255, 190, 70), true, 2.f);
}

}  // namespace im
