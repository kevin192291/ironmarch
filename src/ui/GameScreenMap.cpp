// GameScreen: drawing the map, units, ranges and effects.

#include "ui/GameScreen.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <ctime>

#include "ai/ComputerPlayer.hpp"
#include "save/HallOfFame.hpp"
#include "save/Paths.hpp"
#include "save/Save.hpp"
#include "ui/GameScreenShared.hpp"
#include "ui/MapRender.hpp"

namespace im {

using namespace screen;

// ---------------------------------------------------------------- map

void GameScreen::worldText(const std::string& s, sf::Vector2f pos, unsigned size, sf::Color c, bool center, float outline) {
    sf::Text& t = *mapText_;
    const unsigned k = static_cast<unsigned>(rtScale_);
    t.setString(sf::String::fromUtf8(s.begin(), s.end()));
    t.setCharacterSize(size * k);
    t.setFillColor(c);
    t.setOutlineColor(sf::Color(0, 0, 0, c.a));
    t.setOutlineThickness(outline * static_cast<float>(k));
    t.setScale({1.f / static_cast<float>(k), 1.f / static_cast<float>(k)});
    const sf::FloatRect b = t.getLocalBounds();
    float x = pos.x;
    if (center) x -= (b.position.x + b.size.x / 2.f) / static_cast<float>(k);
    t.setPosition({std::round(x), std::round(pos.y)});
    world_->draw(t);
}

void GameScreen::drawWorld() {
    Game& g = *g_;
    sf::RenderTexture& rt = *world_;
    const sf::Vector2f wsize{static_cast<float>(g.map.w) * kT, static_cast<float>(g.map.h) * kT};
    rt.setView(sf::View(sf::FloatRect({0.f, 0.f}, wsize)));
    rt.clear(kOcean);
    const sf::Vector2f ts{kT, kT};
    const bool command = canCommand();
    Unit* su = selected();

    // 1. terrain and cities
    sf::VertexArray va(sf::PrimitiveType::Triangles);
    for (int y = 0; y < g.map.h; ++y)
        for (int x = 0; x < g.map.w; ++x) addTerrainTile(va, art_, g.map, {x, y}, at({x, y}), time_);
    for (const City& c : g.cities) {
        auto ov = ownerOverride_.find(c.id());
        const int owner = ov != ownerOverride_.end() ? ov->second : c.owner();
        addQuad(va, at(c.pos()), ts, art_.city(c.size(), owner < 0 ? -1 : g.players[static_cast<size_t>(owner)].color));
        if (c.has(B_Bunker)) addQuad(va, at(c.pos()), ts, art_.bunker());
        if (c.isCapital()) addQuad(va, at(c.pos()) + sf::Vector2f{1.f, 1.f}, {10.f, 10.f}, art_.icon(Icon::Star));
    }
    rt.draw(va, &art_.atlas);

    // 3. move range, targets, route
    auto frameTile = [&](sf::VertexArray& v, P p, sf::Color c, float th) {
        const sf::Vector2f a = at(p);
        addSolid(v, art_, {a, {kT, th}}, c);
        addSolid(v, art_, {{a.x, a.y + kT - th}, {kT, th}}, c);
        addSolid(v, art_, {a, {th, kT}}, c);
        addSolid(v, art_, {{a.x + kT - th, a.y}, {th, kT}}, c);
    };
    // A shell's flight: an arc from a to b, higher for longer shots.
    // Shells in a salvo fly on slightly different arcs, so you can see each one.
    auto shellLift = [](const Anim& a) { return a.batch ? 0.8f + 0.2f * static_cast<float>(a.seq % 3) : 1.f; };
    auto arcPoint = [](sf::Vector2f a, sf::Vector2f b, float s, float lift = 1.f) {
        const float h = (6.f + std::hypot(b.x - a.x, b.y - a.y) * 0.3f) * lift;
        return a + (b - a) * s - sf::Vector2f{0.f, h * 4.f * s * (1.f - s)};
    };
    auto crosshair = [&](sf::VertexArray& v, sf::Vector2f c, float r, sf::Color col) {
        for (int pass = 0; pass < 2; ++pass) {
            const float th = pass == 0 ? 3.5f : 1.6f;
            const sf::Color k = pass == 0 ? sf::Color(0, 0, 0, 170) : col;
            constexpr int kSeg = 20;
            for (int i = 0; i < kSeg; ++i) {
                const float a0 = 6.2831853f * static_cast<float>(i) / kSeg;
                const float a1 = 6.2831853f * static_cast<float>(i + 1) / kSeg;
                addLine(v, art_, c + sf::Vector2f{std::cos(a0), std::sin(a0)} * r, c + sf::Vector2f{std::cos(a1), std::sin(a1)} * r, th, k);
            }
            const float in = r * 0.45f, out = r + 4.f;
            addLine(v, art_, c + sf::Vector2f{-out, 0.f}, c + sf::Vector2f{-in, 0.f}, th, k);
            addLine(v, art_, c + sf::Vector2f{in, 0.f}, c + sf::Vector2f{out, 0.f}, th, k);
            addLine(v, art_, c + sf::Vector2f{0.f, -out}, c + sf::Vector2f{0.f, -in}, th, k);
            addLine(v, art_, c + sf::Vector2f{0.f, in}, c + sf::Vector2f{0.f, out}, th, k);
        }
        addSolid(v, art_, {c - sf::Vector2f{1.f, 1.f}, {2.f, 2.f}}, col);
    };
    sf::VertexArray ov(sf::PrimitiveType::Triangles);
    sf::VertexArray aimTop(sf::PrimitiveType::Triangles);  // crosshairs, drawn over the units
    std::vector<P> route;
    P spot = kNoPos;
    if (su && command && aiming_ && zone_.size() == static_cast<size_t>(g.map.w * g.map.h)) {
        // Attack mode: the area the unit can hit is shaded orange, enemies in it get a crosshair.
        const float pulse = 0.5f + 0.5f * std::sin(time_ * 4.f);
        auto inZone = [&](P p) { return g.map.inBounds(p) && zone_[static_cast<size_t>(g.map.index(p))]; };
        for (int i = 0; i < g.map.w * g.map.h; ++i) {
            const P p = g.map.pos(i);
            if (p == su->pos()) continue;
            if (!zone_[static_cast<size_t>(i)]) {
                addSolid(ov, art_, {at(p), ts}, sf::Color(0, 0, 20, 135));
                continue;
            }
            const sf::Vector2f a = at(p);
            addSolid(ov, art_, {a, ts}, sf::Color(255, 130, 40, static_cast<uint8_t>(55 + 25 * pulse)));
            const sf::Color edge(255, 190, 90, 255);
            for (int d = 0; d < 4; ++d) {
                if (inZone(p + kDirs4[d])) continue;
                if (d == 0) addSolid(ov, art_, {a, {kT, 2.f}}, edge);
                if (d == 1) addSolid(ov, art_, {{a.x + kT - 2.f, a.y}, {2.f, kT}}, edge);
                if (d == 2) addSolid(ov, art_, {{a.x, a.y + kT - 2.f}, {kT, 2.f}}, edge);
                if (d == 3) addSolid(ov, art_, {a, {2.f, kT}}, edge);
            }
        }
        frameTile(ov, su->pos(), sf::Color(255, 226, 70), 2.f);
        const bool onTarget = hover_ != kNoPos && std::find(targets_.begin(), targets_.end(), hover_) != targets_.end();
        for (P t : targets_) {
            addSolid(ov, art_, {at(t), ts}, sf::Color(240, 40, 30, 110));
            if (t != hover_) crosshair(aimTop, tileCenter(t), 10.f, sf::Color(255, 90, 70));
        }
        if (onTarget) {
            spot = g.attackSpot(*su, hover_, mm_);
            if (su->isRanged()) {
                // Where the shell will fly.
                // Where the shell will fly: a dashed arc whose dashes march towards the target.
                const sf::Vector2f a = tileCenter(su->pos()), b = tileCenter(hover_);
                const float len = std::hypot(b.x - a.x, b.y - a.y);
                const int segs = std::max(12, static_cast<int>(len / 5.f));
                const float phase = std::fmod(time_ * 1.5f, 1.f);
                for (int pass = 0; pass < 2; ++pass)
                    for (int k = 0; k < segs; ++k) {
                        const float s0 = static_cast<float>(k) / static_cast<float>(segs);
                        const float s1 = static_cast<float>(k + 1) / static_cast<float>(segs);
                        if (std::fmod(s0 * static_cast<float>(segs) / 3.f - phase + 10.f, 1.f) > 0.6f) continue;
                        if (s0 < 0.08f || s1 > 0.94f) continue;
                        addLine(aimTop, art_, arcPoint(a, b, s0), arcPoint(a, b, s1), pass == 0 ? 5.f : 2.5f,
                                pass == 0 ? sf::Color(40, 30, 0, 200) : sf::Color(255, 226, 70));
                    }
            } else if (spot != kNoPos && spot != su->pos()) {
                route = mm_.path(g.map, spot);
            }
            crosshair(aimTop, tileCenter(hover_), 14.f + 1.5f * std::sin(time_ * 8.f), sf::Color(255, 40, 30));
        } else if (hover_ != kNoPos) {
            crosshair(aimTop, tileCenter(hover_), 12.f, inZone(hover_) ? sf::Color(255, 230, 200) : sf::Color(150, 150, 150));
        }
        const sf::Color rc(255, 226, 70);
        for (size_t k = 0; k + 1 < route.size(); ++k)
            addLine(ov, art_, tileCenter(route[k]), tileCenter(route[k + 1]), 5.f, sf::Color(40, 30, 0, 200));
        for (size_t k = 0; k + 1 < route.size(); ++k) addLine(ov, art_, tileCenter(route[k]), tileCenter(route[k + 1]), 3.f, rc);
    } else if (su && command) {
        // Everything the unit cannot reach this turn is dimmed, so the blue area stands out.
        for (int i = 0; i < g.map.w * g.map.h; ++i) {
            const P p = g.map.pos(i);
            if (mm_.stop[static_cast<size_t>(i)] || p == su->pos()) continue;
            if (std::find(targets_.begin(), targets_.end(), p) != targets_.end()) continue;
            addSolid(ov, art_, {at(p), ts}, sf::Color(0, 0, 20, 85));
        }
        const float pulse = 0.5f + 0.5f * std::sin(time_ * 4.f);
        for (int i = 0; i < g.map.w * g.map.h; ++i) {
            if (!mm_.stop[static_cast<size_t>(i)]) continue;
            const P p = g.map.pos(i);
            const sf::Vector2f a = at(p);
            addSolid(ov, art_, {a, ts}, sf::Color(60, 150, 255, static_cast<uint8_t>(110 + 30 * pulse)));
            const sf::Color edge(210, 240, 255, 255);
            for (int d = 0; d < 4; ++d) {
                const P q = p + kDirs4[d];
                if (mm_.canStop(g.map, q) || q == su->pos()) continue;
                if (d == 0) addSolid(ov, art_, {a, {kT, 2.f}}, edge);
                if (d == 1) addSolid(ov, art_, {{a.x + kT - 2.f, a.y}, {2.f, kT}}, edge);
                if (d == 2) addSolid(ov, art_, {{a.x, a.y + kT - 2.f}, {kT, 2.f}}, edge);
                if (d == 3) addSolid(ov, art_, {a, {2.f, kT}}, edge);
            }
        }
        for (P t : targets_) {
            addSolid(ov, art_, {at(t), ts}, sf::Color(240, 40, 30, 130));
            frameTile(ov, t, sf::Color(255, 90, 70, 255), 2.f);
            addQuad(ov, at(t) + sf::Vector2f{8.f, 8.f}, {16.f, 16.f}, art_.icon(Icon::Attack), sf::Color(255, 255, 255, 220));
        }
        if (hover_ != kNoPos) {
            if (mm_.canStop(g.map, hover_)) {
                route = mm_.path(g.map, hover_);
            } else if (std::find(targets_.begin(), targets_.end(), hover_) != targets_.end()) {
                spot = g.attackSpot(*su, hover_, mm_);
                if (spot != kNoPos && spot != su->pos()) route = mm_.path(g.map, spot);
            }
        }
        // Route: a thick yellow line from the unit to the destination.
        const sf::Color rc(255, 226, 70);
        for (size_t k = 0; k + 1 < route.size(); ++k) {
            const sf::Vector2f a = tileCenter(route[k]);
            const sf::Vector2f b = tileCenter(route[k + 1]);
            const sf::Vector2f lo{std::min(a.x, b.x), std::min(a.y, b.y)};
            const sf::Vector2f hi{std::max(a.x, b.x), std::max(a.y, b.y)};
            addSolid(ov, art_, {{lo.x - 3.f, lo.y - 3.f}, {hi.x - lo.x + 6.f, hi.y - lo.y + 6.f}}, sf::Color(40, 30, 0, 200));
        }
        for (size_t k = 0; k + 1 < route.size(); ++k) {
            const sf::Vector2f a = tileCenter(route[k]);
            const sf::Vector2f b = tileCenter(route[k + 1]);
            const sf::Vector2f lo{std::min(a.x, b.x), std::min(a.y, b.y)};
            const sf::Vector2f hi{std::max(a.x, b.x), std::max(a.y, b.y)};
            addSolid(ov, art_, {{lo.x - 2.f, lo.y - 2.f}, {hi.x - lo.x + 4.f, hi.y - lo.y + 4.f}}, rc);
        }
        if (!route.empty()) {
            const sf::Vector2f e = tileCenter(route.back());
            addSolid(ov, art_, {{e.x - 6.f, e.y - 6.f}, {12.f, 12.f}}, sf::Color(40, 30, 0, 220));
            addSolid(ov, art_, {{e.x - 5.f, e.y - 5.f}, {10.f, 10.f}}, rc);
        }
    }
    if (hover_ != kNoPos && dlg_ == Dlg::None && !aiming_) frameTile(ov, hover_, sf::Color(255, 255, 255, 190), 1.f);
    if (pingTime_ > 0.f && ping_ != kNoPos && std::fmod(pingTime_, 0.4f) < 0.25f) frameTile(ov, ping_, sf::Color(255, 240, 80), 2.f);
    rt.draw(ov, &art_.atlas);

    // What is playing now: one anim, or a whole salvo of shells.
    const std::vector<const Anim*> live = liveAnims();
    sf::VertexArray under(sf::PrimitiveType::Triangles);
    sf::VertexArray over(sf::PrimitiveType::Triangles);
    // Show who is acting: a frame in the actor's colour, a trail for moves, a line from attacker to target.
    for (const Anim* front : live) {
        if (front->player < 0) continue;
        const sf::Color team = kPlayerColors[g.players[static_cast<size_t>(front->player)].color];
        const float blink = 0.6f + 0.4f * std::sin(time_ * 14.f);
        const sf::Color tc(team.r, team.g, team.b, static_cast<uint8_t>(255 * blink));
        if (front->kind == Ev::Move && front->path.size() >= 2) {
            const float steps = static_cast<float>(front->path.size() - 1);
            const float f = std::clamp(front->t / front->dur, 0.f, 1.f) * steps;
            sf::Vector2f last = tileCenter(front->path[0]);
            for (size_t i = 0; i + 1 < front->path.size(); ++i) {
                const float seg = std::clamp(f - static_cast<float>(i), 0.f, 1.f);
                if (seg <= 0.f) break;
                const sf::Vector2f a = tileCenter(front->path[i]);
                const sf::Vector2f b = a + (tileCenter(front->path[i + 1]) - a) * seg;
                addLine(under, art_, a, b, 5.f, sf::Color(0, 0, 0, 160));
                addLine(under, art_, a, b, 3.f, sf::Color(team.r, team.g, team.b, 220));
                last = b;
            }
            addSolid(under, art_, {tileCenter(front->path[0]) - sf::Vector2f{4.f, 4.f}, {8.f, 8.f}}, sf::Color(team.r, team.g, team.b, 200));
            (void)last;
            frameTile(over, front->path.back(), tc, 2.f);
        } else if (front->kind == Ev::Attack) {
            const sf::Vector2f a = tileCenter(front->from);
            const sf::Vector2f b = tileCenter(front->to);
            if (front->ranged) {
                const float lift = shellLift(*front);
                constexpr int kSeg = 16;
                for (int k = 0; k < kSeg; ++k) {
                    if (k % 2) continue;
                    const sf::Vector2f p0 = arcPoint(a, b, static_cast<float>(k) / kSeg, lift);
                    const sf::Vector2f p1 = arcPoint(a, b, static_cast<float>(k + 1) / kSeg, lift);
                    addLine(under, art_, p0, p1, 4.f, sf::Color(0, 0, 0, 150));
                    addLine(under, art_, p0, p1, 2.f, sf::Color(255, 140, 60, 230));
                }
            } else {
                addLine(under, art_, a, b, 5.f, sf::Color(0, 0, 0, 170));
                addLine(under, art_, a, b, 3.f, sf::Color(255, 70, 50, 240));
            }
            frameTile(over, front->from, tc, 2.f);
            frameTile(over, front->to, sf::Color(255, 60, 40, static_cast<uint8_t>(255 * blink)), 2.f);
        } else if (front->kind == Ev::Claim || front->kind == Ev::Recruit) {
            frameTile(over, front->to, tc, 2.f);
        }
    }
    rt.draw(under, &art_.atlas);

    // 4. units
    sf::VertexArray uv(sf::PrimitiveType::Triangles);
    struct HpTag {
        sf::Vector2f pos;
        int hp;
    };
    std::vector<HpTag> tags;
    sf::Vector2f selPos{-1000.f, -1000.f};
    auto drawUnit = [&](const Unit& u) {
        sf::Vector2f pos = at(u.pos());
        for (const Anim& a : anims_) {
            if (a.kind != Ev::Move || a.unit != u.id()) continue;
            if (a.started) {
                const float steps = static_cast<float>(a.path.size() - 1);
                const float f = std::clamp(a.t / a.dur, 0.f, 1.f) * steps;
                const size_t i = std::min(static_cast<size_t>(f), a.path.size() - 2);
                const float fr = f - static_cast<float>(i);
                pos = at(a.path[i]) + (at(a.path[i + 1]) - at(a.path[i])) * fr;
            } else {
                pos = at(a.path.front());
            }
            break;
        }
        for (const Anim* front : live) {
            if (front->kind != Ev::Attack) continue;
            if (front->unit == u.id()) {
                const sf::Vector2f dir = at(front->to) - at(front->from);
                const float len = std::max(1.f, std::hypot(dir.x, dir.y));
                if (front->ranged) {
                    pos -= dir / len * (3.f * std::max(0.f, 1.f - front->t / 0.12f));  // recoil
                } else {
                    const float h = front->hitAt;
                    const float f = front->t < h ? front->t / h : std::max(0.f, 1.f - (front->t - h) / 0.12f);
                    pos += dir / len * (7.f * f);
                }
            } else if (front->other == u.id() && front->t > front->hitAt && front->t < front->hitAt + 0.16f) {
                pos.x += std::sin(front->t * 90.f) * 2.f;
            }
        }
        const bool isSel = su && u.id() == su->id();
        if (isSel) {
            pos.y -= std::abs(std::sin(time_ * 6.f)) * 2.f;
            selPos = pos;
        }
        auto fl = faceLeft_.find(u.id());
        const bool left = fl != faceLeft_.end() ? fl->second : u.pos().x > g.map.w / 2;
        sf::Color tint = sf::Color::White;
        if (u.owner() == g.current && humanTurn() && u.isDone()) tint = sf::Color(120, 120, 120);
        const sf::Color team = kPlayerColors[g.players[static_cast<size_t>(u.owner())].color];
        const auto mul = [](sf::Color a, sf::Color b) {
            return sf::Color(static_cast<uint8_t>(a.r * b.r / 255), static_cast<uint8_t>(a.g * b.g / 255), static_cast<uint8_t>(a.b * b.b / 255), a.a);
        };
        addSolid(uv, art_, {pos + sf::Vector2f{3.f, 26.f}, {26.f, 6.f}}, sf::Color(0, 0, 0, 200));
        addSolid(uv, art_, {pos + sf::Vector2f{4.f, 27.f}, {24.f, 4.f}}, mul(team, tint));
        const sf::IntRect src = art_.unit(u.type(), g.players[static_cast<size_t>(u.owner())].color);
        if (left) addQuad(uv, pos + sf::Vector2f{kT, 0.f}, {-kT, kT}, src, tint);
        else addQuad(uv, pos, ts, src, tint);
        auto ho = hpOverride_.find(u.id());
        const int hp = ho != hpOverride_.end() ? ho->second : u.hp();
        if (hp < kMaxHp) tags.push_back({pos, hp});
    };
    // Units sharing a tile (a city garrison) are drawn as one piece with a count badge.
    struct CountTag {
        sf::Vector2f pos;
        int n;
    };
    std::vector<CountTag> counts;
    std::map<int, std::vector<const Unit*>> stacks;
    std::vector<const Unit*> moving;
    for (const Unit& u : g.units) {
        bool hidden = false;
        for (const Ghost& gh : ghosts_)
            if (gh.u->id() == u.id()) hidden = true;
        if (hidden) continue;
        P tile = u.pos();
        bool walking = false;
        for (const Anim& a : anims_) {
            if (a.kind != Ev::Move || a.unit != u.id()) continue;
            if (a.started) walking = true;
            else tile = a.path.front();
            break;
        }
        if (walking) moving.push_back(&u);
        else stacks[g.map.index(tile)].push_back(&u);
    }
    for (const auto& [idx, list] : stacks) {
        auto rank = [&](const Unit* u) {
            if (su && u->id() == su->id()) return 1 << 30;
            for (const Anim* a : live)
                if (a->kind == Ev::Attack && (a->unit == u->id() || a->other == u->id())) return 1 << 29;
            return unitKind(u->type()).defense() * u->hp();
        };
        const Unit* top = list.front();
        for (const Unit* u : list)
            if (rank(u) > rank(top)) top = u;
        drawUnit(*top);
        if (list.size() > 1) counts.push_back({at(g.map.pos(idx)), static_cast<int>(list.size())});
    }
    for (const Unit* u : moving) drawUnit(*u);
    for (const Ghost& gh : ghosts_)
        if (curSeq_ < gh.seq) drawUnit(*gh.u);
    if (selPos.x > -999.f) {
        const float pulse = 0.5f + 0.5f * std::sin(time_ * 7.f);
        const sf::Color yc(255, 230, 60, static_cast<uint8_t>(150 + 105 * pulse));
        const float L = 8.f;
        for (int cx = 0; cx < 2; ++cx)
            for (int cy = 0; cy < 2; ++cy) {
                const float x = selPos.x + (cx ? kT - L : 0.f) + (cx ? 1.f : -1.f);
                const float y = selPos.y + (cy ? kT - 2.f : 0.f) + (cy ? 1.f : -1.f);
                addSolid(uv, art_, {{x, y}, {L, 2.f}}, yc);
                addSolid(uv, art_, {{selPos.x + (cx ? kT - 2.f : 0.f) + (cx ? 1.f : -1.f), selPos.y + (cy ? kT - L : 0.f) + (cy ? 1.f : -1.f)}, {2.f, L}}, yc);
            }
    }
    for (const HpTag& t : tags) addSolid(uv, art_, {{t.pos.x + kT - 11.f, t.pos.y + kT - 12.f}, {11.f, 11.f}}, sf::Color(0, 0, 0, 210));
    for (const CountTag& c : counts) {
        addSolid(uv, art_, {{c.pos.x + kT - 15.f, c.pos.y}, {15.f, 12.f}}, sf::Color(255, 240, 160, 240));
        addSolid(uv, art_, {{c.pos.x + kT - 14.f, c.pos.y + 1.f}, {13.f, 10.f}}, sf::Color(20, 20, 20, 240));
    }
    rt.draw(uv, &art_.atlas);
    uv.clear();

    for (const Anim* front : live) {
        if (front->kind != Ev::Attack || !front->ranged) continue;
        const sf::Vector2f a = tileCenter(front->from);
        const sf::Vector2f b = tileCenter(front->to);
        const float lift = shellLift(*front);
        const float launch = 0.04f;
        if (front->t < 0.1f) {
            const sf::Vector2f m = arcPoint(a, b, 0.06f, lift);
            addSolid(over, art_, {m - sf::Vector2f{4.f, 4.f}, {8.f, 8.f}}, sf::Color(255, 210, 90, 230));
            addSolid(over, art_, {m - sf::Vector2f{2.f, 2.f}, {4.f, 4.f}}, sf::Color(255, 255, 230));
        }
        if (front->t >= launch && front->t < front->hitAt) {
            const float s = (front->t - launch) / (front->hitAt - launch);
            for (int k = 4; k >= 1; --k) {
                const sf::Vector2f q = arcPoint(a, b, std::max(0.f, s - 0.03f * static_cast<float>(k)), lift);
                const float r = 1.5f + static_cast<float>(k) * 1.f;
                addSolid(over, art_, {q - sf::Vector2f{r, r}, {2.f * r, 2.f * r}}, sf::Color(210, 210, 210, static_cast<uint8_t>(160 - 40 * k)));
            }
            const sf::Vector2f q = arcPoint(a, b, s, lift);
            addSolid(over, art_, {q - sf::Vector2f{6.f, 6.f}, {12.f, 12.f}}, sf::Color(255, 160, 40, 90));
            addSolid(over, art_, {q - sf::Vector2f{4.f, 4.f}, {8.f, 8.f}}, sf::Color(30, 30, 30));
            addSolid(over, art_, {q - sf::Vector2f{2.f, 2.f}, {4.f, 4.f}}, sf::Color(255, 220, 110));
        }
    }
    rt.draw(over, &art_.atlas);
    rt.draw(aimTop, &art_.atlas);
    for (const Boom& b : booms_) {
        const float life = 0.5f;
        const int frame = std::clamp(static_cast<int>(b.t / life * 4.f), 0, 3);
        const float s = b.big ? 46.f : 26.f;
        addQuad(uv, {b.pos.x - s / 2.f, b.pos.y - s / 2.f}, {s, s}, art_.explosion(frame));
    }
    rt.draw(uv, &art_.atlas);

    // 5. text over units: city names, HP, floating numbers
    for (const City& c : g.cities) {
        auto ov = ownerOverride_.find(c.id());
        const int owner = ov != ownerOverride_.end() ? ov->second : c.owner();
        const sf::Color col = owner < 0 ? sf::Color(235, 235, 235) : kPlayerColors[g.players[static_cast<size_t>(owner)].color];
        worldText(c.name(), at(c.pos()) + sf::Vector2f{kT / 2.f, kT - 3.f}, 9, col, true, 1.6f);
    }
    for (const HpTag& t : tags)
        worldText(std::to_string(t.hp), t.pos + sf::Vector2f{kT - 5.5f, kT - 13.f}, 9, sf::Color::White, true);
    for (const CountTag& c : counts)
        worldText("x" + std::to_string(c.n), c.pos + sf::Vector2f{kT - 7.5f, -1.f}, 9, sf::Color(255, 240, 160), true);
    if (su && command && aiming_ && volley_) {
        // The whole squad is aiming: say so over its tile.
        const float bob = std::sin(time_ * 5.f) * 1.5f;
        worldText("ALL " + std::to_string(squad_.size()), at(su->pos()) + sf::Vector2f{kT / 2.f, -9.f + bob}, 10, sf::Color(255, 190, 70), true, 2.f);
    }
    for (const Floater& f : floaters_) {
        const float k = std::clamp(f.t / 1.3f, 0.f, 1.f);
        sf::Color c = f.color;
        c.a = static_cast<uint8_t>(255.f * (k < 0.7f ? 1.f : (1.f - k) / 0.3f));
        worldText(f.text, f.pos - sf::Vector2f{0.f, 22.f * k + 8.f}, 12, c, true, 2.f);
    }
    rt.display();
}

void GameScreen::drawMap() {
    Game& g = *g_;
    ui_.rect(rMap_, sf::Color(24, 52, 104));
    hover_ = (ui_.enabled && ui_.hover(rMap_)) ? tileAtMouse() : kNoPos;
    if (!world_) return;
    drawWorld();
    // The map is drawn in screen pixels, not UI units, so it stays sharp.
    t_->setView(sf::View(sf::FloatRect({0.f, 0.f}, sf::Vector2f(t_->getSize()))));
    sf::Texture& tex = const_cast<sf::Texture&>(world_->getTexture());
    const float s = mapScale_ / static_cast<float>(rtScale_);
    tex.setSmooth(std::abs(s - 1.f) > 0.001f);
    sf::Sprite sp(tex);
    sp.setPosition(mapOrigin_);
    sp.setScale({s, s});
    t_->draw(sp);
    t_->setView(ui_.view());

    // What would a click do? Shown in the status bar, and as a tooltip for attacks.
    hint_.clear();
    Unit* su = selected();
    if (!humanTurn() && !g.over) {
        hint_ = caption_.empty() ? "The " + g.players[static_cast<size_t>(g.current)].empire + " is moving." : caption_;
        hint_ += "   (Hold Space to speed up.)";
    } else if (g.over) {
        hint_ = "The game is over.";
    } else if (su && canCommand()) {
        const Unit& ui = unitKind(su->type());
        hint_ = std::string(ui.name()) + " selected: click a blue tile to move, or a red enemy to attack (A: aim). Right-click cancels.";
        if (su->hasMoved()) hint_ = std::string(ui.name()) + " has moved: click a red enemy to attack, or press Space to finish.";
        const int n = static_cast<int>(squad_.size());
        if (aiming_) hint_ = std::string(ui.name()) + " is aiming: click an enemy with a crosshair. Esc or right-click: back to moving.";
        if (aiming_ && volley_)
            hint_ = "All " + std::to_string(n) + " " + plural(su->type(), n) +
                    " are aiming together: click an enemy with a crosshair. A: one at a time. Esc: back to moving.";
        else if (n >= 2 && !aiming_)
            hint_ += " G: all " + std::to_string(n) + " here attack together.";
        if (hover_ != kNoPos) {
            const P spot = g.attackSpot(*su, hover_, mm_);
            const Unit* tu = spot != kNoPos ? g.defenderAt(*su, spot, hover_) : nullptr;
            if (tu && aiming_ && volley_ && std::find(targets_.begin(), targets_.end(), hover_) != targets_.end()) {
                // Work the whole volley out on a copy of the board.
                const VolleyResult r = g.previewVolley(su->id(), hover_);
                const Player& ep = g.players[static_cast<size_t>(tu->owner())];
                const int there = r.left + r.destroyed;
                const bool gun = ui.maxRange() > 1;
                std::string tip = "All " + std::to_string(n) + " " + plural(su->type(), n) + (gun ? " fire at " : " attack ") +
                                  (there > 1 ? "the " + std::to_string(there) + " " + ep.adjective() + " units here" : "the " + ep.adjective() + " " + unitKind(tu->type()).name()) +
                                  ":\n";
                if (r.left == 0)
                    tip += (there > 1 ? "all destroyed" : "destroyed") + std::string(" by ") + std::to_string(r.shots) + (gun ? " shots" : " attacks") +
                           (r.shots < r.squad ? ", " + std::to_string(r.squad - r.shots) + " stay ready." : ".");
                else
                    tip += std::to_string(r.shots) + (gun ? " shots: " : " attacks: ") +
                           (r.destroyed > 0 ? std::to_string(r.destroyed) + " destroyed, " + std::to_string(r.left) + " left." : "it is left with " + std::to_string(r.hpLeft) + " HP.");
                if (r.lost > 0) tip += "\nCounter-attacks destroy " + std::to_string(r.lost) + " of yours.";
                else if (r.taken > 0) tip += "\nCounter-attacks cost you " + std::to_string(r.taken) + " HP in all.";
                else if (gun) tip += "\nGuns cannot be hit back.";
                ui_.tooltip(tip);
                hint_ = "Click to attack together. " + tip;
                std::replace(hint_.begin(), hint_.end(), '\n', ' ');
            } else if (tu && std::find(targets_.begin(), targets_.end(), hover_) != targets_.end()) {
                const AttackPreview pv = g.preview(*su, spot, *tu);
                const Player& ep = g.players[static_cast<size_t>(tu->owner())];
                std::string tip = "Attack the " + ep.adjective() + " " + unitKind(tu->type()).name() + ":\n";
                tip += pv.kills ? "it is destroyed (" + std::to_string(pv.dmg) + " damage)." : "it loses " + std::to_string(pv.dmg) + " HP.";
                if (pv.counter > 0) tip += "\nIt strikes back: you lose " + std::to_string(pv.counter) + " HP" + (pv.dies ? " and are destroyed!" : ".");
                else if (!pv.kills) tip += "\nIt cannot strike back.";
                ui_.tooltip(tip);
                hint_ = (ui.maxRange() > 1 ? "Click to fire. " : "Click to attack. ") + tip;
                std::replace(hint_.begin(), hint_.end(), '\n', ' ');
            } else if (aiming_) {
                const bool inZone = !zone_.empty() && zone_[static_cast<size_t>(g.map.index(hover_))];
                if (hover_ == su->pos()) hint_ = "Click to stop aiming and go back to moving.";
                else if (inZone) hint_ = "In range, but there is no enemy here to hit.";
                else hint_ = "Out of range. The " + std::string(ui.name()) + " can only hit inside the shaded area.";
            } else if (mm_.canStop(g.map, hover_)) {
                const City* c = g.cityAt(hover_);
                if (c && c->owner() != viewer_)
                    hint_ = "Click to move here and " + std::string(c->owner() < 0 ? "claim " : "capture ") + c->name() + " (+" +
                            std::to_string(c->tax()) + " credits a turn).";
                else if (c)
                    hint_ = "Click to move into " + c->name() + " (" + std::to_string(g.countAt(hover_)) + " units inside). Defence +" +
                            std::to_string(g.defensePct(hover_)) + "%.";
                else
                    hint_ = "Click to move here. Defence on this tile: +" + std::to_string(g.defensePct(hover_)) + "%.";
            } else if (const City* c = g.cityAt(hover_)) {
                if (hover_ == su->pos() || c->owner() == viewer_)
                    hint_ = "Click to open " + c->name() + ".";
                else
                    hint_ = "Out of reach this turn. Click to look at " + c->name() + ".";
            } else if (hover_ == su->pos()) {
                hint_ = "Click again to cancel the selection.";
            } else {
                hint_ = "Out of range this turn. Blue tiles are reachable.";
            }
        }
    } else if (canCommand()) {
        hint_ = "Click one of your units to select it (bright ones can still act). Click your city to recruit and build.";
        if (hover_ != kNoPos) {
            if (const City* c = g.cityAt(hover_); c && c->owner() == viewer_) {
                const int n = g.countAt(hover_);
                hint_ = "Click to open " + c->name() + ": build, recruit" +
                        (n > 0 ? ", and give orders to the " + std::to_string(n) + (n == 1 ? " unit" : " units") + " inside." : ".");
            } else if (c) {
                hint_ = "Click to look at " + c->name() + (c->owner() < 0 ? " (neutral: walk a unit in to claim it)." : ".");
            } else if (const Unit* tu = g.unitAt(hover_); tu && tu->owner() == viewer_) {
                hint_ = g.canAct(*tu) ? "Click to select this unit." : "This unit has finished for this turn.";
            }
        }
    }

    if (ui_.enabled && hover_ != kNoPos) {
        if (ui_.clicked(rMap_, 0)) clickTile(hover_);
        if (ui_.clicked(rMap_, 1)) {
            if (aiming_) setAiming(false);
            else {
                deselect();
                inspect_ = hover_;
            }
        }
    }
}

}  // namespace im
