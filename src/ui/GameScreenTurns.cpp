// GameScreen: turn flow (computer turns, the event queue) and animations.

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

// ---------------------------------------------------------------- turn flow

void GameScreen::detectTurnStart() {
    if (g_->turn == lastTurn_ && g_->current == lastPlayer_) return;
    lastTurn_ = g_->turn;
    lastPlayer_ = g_->current;
    caption_.clear();
    if (g_->over) return;
    const Player& p = g_->players[static_cast<size_t>(g_->current)];
    if (!p.human) {
        aiPause_ = aiSpeed == 2 ? 0.f : 0.25f;
        return;
    }
    viewer_ = g_->current;
    deselect();
    disbandArmed_ = false;
    int humans = 0;
    for (const Player& o : g_->players)
        if (o.human && o.alive) ++humans;
    if (humans > 1) dlg_ = Dlg::Handover;
    if (!saveToFile(*g_, savePath("autosave"))) setStatus("Autosave failed!");
    banner_ = "Turn " + std::to_string(g_->turn);
    bannerSub_ = p.empire + ": your move. Income " + plus(g_->income(viewer_)) + " credits.";
    bannerTime_ = 2.2f;
    snd_.play(Sfx::Turn, 45.f);
}

void GameScreen::runAi() {
    if (g_->over || dlg_ != Dlg::None || humanTurn()) return;
    if (aiPause_ > 0.f) {
        aiPause_ -= dt_ * speedFactor();
        return;
    }
    sf::Clock budget;
    for (int i = 0; i < 400; ++i) {
        const bool more = ai_.step(*g_, g_->current);
        if (!more) {
            g_->endTurn();
            drainEvents();
            break;
        }
        drainEvents();
        if (!anims_.empty() || budget.getElapsedTime().asMilliseconds() > 12) break;
    }
}

void GameScreen::drainEvents(bool salvo) {
    const Game& g = *g_;
    // Does this happen near the viewer's units or cities?
    auto nearMe = [&](P p, int r) {
        if (p == kNoPos) return false;
        for (const Unit& u : g.units)
            if (u.owner() == viewer_ && manhattan(u.pos(), p) <= r) return true;
        for (const City& c : g.cities)
            if (c.owner() == viewer_ && manhattan(c.pos(), p) <= r) return true;
        return false;
    };
    std::map<int, int> destroyedOwner;  // units already removed from the game by the time we animate
    for (const GameEvent& e : g_->events)
        if (e.kind == Ev::Destroyed) destroyedOwner[e.unit] = e.player;
    auto ownerOf = [&](int uid) {
        if (const Unit* u = g.unit(uid)) return u->owner();
        auto it = destroyedOwner.find(uid);
        return it != destroyedOwner.end() ? it->second : -1;
    };
    // A salvo: guns fire a fraction of a second apart and their shells fly together.
    const int batch = salvo ? ++batchSeq_ : 0;
    float nextShot = 0.f;
    std::map<int, float> landsAt;  // unit id -> when the shell that hits it lands, in the salvo
    for (const GameEvent& e : g_->events) {
        const bool byHuman = e.player >= 0 && e.player < static_cast<int>(g.players.size()) &&
                             g.players[static_cast<size_t>(e.player)].human;
        const bool animate = aiSpeed < 2 || byHuman;
        Anim a;
        a.kind = e.kind;
        a.unit = e.unit;
        a.other = e.other;
        a.player = e.player;
        a.from = e.from;
        a.to = e.to;
        a.a = e.a;
        a.b = e.b;
        a.focus = e.player == viewer_ || nearMe(e.to, 2) || ownerOf(e.other) == viewer_ || (e.kind == Ev::Claim && e.a == viewer_);
        switch (e.kind) {
            case Ev::Move:
                if (!animate || e.path.size() < 2) break;
                a.path = e.path;
                a.dur = 0.08f * static_cast<float>(e.path.size() - 1);
                a.seq = ++seq_;
                anims_.push_back(a);
                break;
            case Ev::Attack:
                if (!animate) break;
                // Show the HP from before the fight until each blow lands (the first attack's, if several hit one unit).
                hpOverride_.try_emplace(e.unit, e.hpA);
                hpOverride_.try_emplace(e.other, e.hpB);
                a.hpA = e.hpA;
                a.hpB = e.hpB;
                if (const Unit* au = g_->unit(e.unit); au && au->isRanged()) {
                    // A shell flies the distance first: longer shots take a little longer.
                    a.ranged = true;
                    const float d = std::hypot(static_cast<float>(e.to.x - e.from.x), static_cast<float>(e.to.y - e.from.y));
                    a.hitAt = 0.14f + 0.05f * d;
                    if (batch) {
                        a.batch = batch;
                        a.delay = nextShot;
                        nextShot += 0.13f;
                        landsAt[e.other] = a.delay + a.hitAt;
                    }
                }
                a.dur = a.hitAt + 0.34f;
                a.seq = ++seq_;
                anims_.push_back(a);
                break;
            case Ev::Destroyed: {
                if (!animate) break;
                a.dur = 0.35f;
                a.seq = ++seq_;
                if (auto it = landsAt.find(e.unit); batch && it != landsAt.end()) {
                    a.batch = batch;  // blows up when its shell lands, while the others are still flying
                    a.delay = it->second;
                }
                anims_.push_back(a);
                // The unit is already gone from the game: keep a copy on screen until its explosion plays.
                std::shared_ptr<Unit> copy = UnitCatalog::instance().create(e.other, e.unit, e.player, e.to);
                auto it = hpOverride_.find(e.unit);
                copy->restore(it != hpOverride_.end() ? it->second : 1, false, false, 0);
                Ghost gh;
                gh.u = std::move(copy);
                gh.seq = a.seq;
                ghosts_.push_back(gh);
                break;
            }
            case Ev::Claim:
                if (!animate) break;
                ownerOverride_[e.other] = e.a;
                a.dur = 0.45f;
                a.seq = ++seq_;
                anims_.push_back(a);
                break;
            case Ev::Recruit:
                if (!animate) break;
                a.dur = 0.15f;
                a.seq = ++seq_;
                anims_.push_back(a);
                break;
            case Ev::Built:
                if (e.player == viewer_) snd_.play(Sfx::Build, 45.f);
                break;
            case Ev::Unlocked:
                if (byHuman) {
                    banner_ = std::string("New unit: ") + unitKind(e.other).name() + "!";
                    bannerSub_ = unitKind(e.other).needsFactory() ? "Recruit it in a city with a Factory." : "Recruit it in any of your cities.";
                    bannerTime_ = 2.6f;
                    snd_.play(Sfx::Tech, 55.f);
                }
                break;
            case Ev::Eliminated:
                banner_ = "The " + g.players[static_cast<size_t>(e.player)].empire + " has fallen!";
                bannerSub_ = "Conquered by the " + g.players[static_cast<size_t>(e.a)].empire + ".";
                bannerTime_ = 2.8f;
                snd_.play(e.player == viewer_ ? Sfx::Defeat : Sfx::Victory, 55.f);
                break;
            default:
                break;
        }
    }
    g_->events.clear();
}

void GameScreen::updateAnims(float dt) {
    for (Floater& f : floaters_) f.t += dt;
    floaters_.erase(std::remove_if(floaters_.begin(), floaters_.end(), [](const Floater& f) { return f.t > 1.3f; }), floaters_.end());
    for (Boom& b : booms_) b.t += dt;
    booms_.erase(std::remove_if(booms_.begin(), booms_.end(), [](const Boom& b) { return b.t > 0.5f; }), booms_.end());

    // Several short anims can finish in one frame.
    for (int guard = 0; guard < 8 && !anims_.empty(); ++guard) {
        Anim& f = anims_.front();
        if (!f.started) {
            f.started = true;
            curSeq_ = f.seq;
            ghosts_.erase(std::remove_if(ghosts_.begin(), ghosts_.end(), [&](const Ghost& gh) { return gh.seq <= curSeq_ && gh.seq != f.seq; }),
                          ghosts_.end());
            startAnim(f);
        }
        f.t += dt;
        dt = 0.f;
        if (f.batch == 0) {
            if (f.kind == Ev::Attack) stepAttack(f);
            if (f.t < f.dur) break;
            if (f.kind == Ev::Claim) ownerOverride_.erase(f.other);
            anims_.pop_front();
            continue;
        }
        // A salvo: the anims of one batch play together, each from its own delay; the batch ends when all have.
        const float clock = f.t;
        size_t n = 0;
        bool playing = false;
        for (; n < anims_.size() && anims_[n].batch == f.batch; ++n) {
            Anim& a = anims_[n];
            if (!a.started) {
                if (clock < a.delay) {
                    playing = true;
                    continue;
                }
                a.started = true;
                startAnim(a);
            }
            a.t = clock - a.delay;
            if (a.kind == Ev::Attack) stepAttack(a);
            if (a.t < a.dur) playing = true;
        }
        if (playing) break;
        for (size_t k = 0; k < n; ++k) anims_.pop_front();
    }
    if (anims_.empty()) {
        ghosts_.clear();
        hpOverride_.clear();
        ownerOverride_.clear();
    }
}

void GameScreen::startAnim(Anim& a) {
    const bool mine = a.player == viewer_;
    auto cap = [](std::string s) {
        if (!s.empty()) s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
        return s;
    };
    const std::string empire = a.player >= 0 ? g_->players[static_cast<size_t>(a.player)].empire : "";
    switch (a.kind) {
        case Ev::Move: caption_ = cap(unitLabel(a.unit)) + " moves."; break;
        case Ev::Attack:
            caption_ = cap(unitLabel(a.unit)) + " attacks " + unitLabel(a.other) + ": -" + std::to_string(a.a) + " HP" +
                       (a.b > 0 ? ", it strikes back: -" + std::to_string(a.b) + " HP." : ".");
            break;
        case Ev::Destroyed: caption_ = cap(unitLabel(a.unit)) + " is destroyed!"; break;
        case Ev::Claim: {
            const City* c = g_->city(a.other);
            const std::string cn = c ? c->name() : "a city";
            caption_ = a.a == kNeutral ? "The " + empire + " claims " + cn + "."
                                       : "The " + empire + " captures " + cn + " from the " +
                                             g_->players[static_cast<size_t>(a.a)].empire + "!";
            break;
        }
        case Ev::Recruit: {
            const City* c = g_->city(a.other);
            caption_ = "The " + empire + " recruits " + unitLabel(a.unit) + (c ? " in " + c->name() : "") + ".";
            break;
        }
        default: break;
    }
    switch (a.kind) {
        case Ev::Move: {
            const int dx = a.path.back().x - a.path.front().x;
            if (dx != 0) faceLeft_[a.unit] = dx < 0;
            snd_.play(Sfx::Move, mine ? 35.f : 22.f);
            break;
        }
        case Ev::Attack:
            if (a.to.x != a.from.x) faceLeft_[a.unit] = a.to.x < a.from.x;
            if (a.to.x != a.from.x) faceLeft_[a.other] = a.from.x < a.to.x;
            if (a.ranged) snd_.play(Sfx::Shot, a.focus ? 30.f : 12.f);  // the gun fires
            break;
        case Ev::Destroyed:
            ghosts_.erase(std::remove_if(ghosts_.begin(), ghosts_.end(), [&](const Ghost& gh) { return gh.seq == a.seq; }), ghosts_.end());
            booms_.push_back({tileCenter(a.to), 0.f, true});
            snd_.play(Sfx::Explode, 60.f);
            break;
        case Ev::Claim: {
            ownerOverride_.erase(a.other);
            const City* c = g_->city(a.other);
            const sf::Color col = kPlayerColors[g_->players[static_cast<size_t>(a.player)].color];
            floaters_.push_back({tileCenter(a.to) - sf::Vector2f{0.f, 10.f},
                                 (a.a == kNeutral ? "Claimed! +" : "Captured! +") + std::to_string(c ? c->tax() : 0), col, 0.f});
            snd_.play(Sfx::Found, mine ? 60.f : 40.f);
            break;
        }
        case Ev::Recruit:
            floaters_.push_back({tileCenter(a.to) - sf::Vector2f{0.f, 8.f}, "New!", sf::Color(255, 255, 200), 0.f});
            if (mine) snd_.play(Sfx::Build, 40.f);
            break;
        default:
            break;
    }
}

void GameScreen::stepAttack(Anim& a) {
    if (!a.hit && a.t >= a.hitAt) {
        a.hit = true;
        hpOverride_[a.other] = std::max(0, a.hpB - a.a);
        floaters_.push_back({tileCenter(a.to), "-" + std::to_string(a.a), sf::Color(255, 80, 60), 0.f});
        booms_.push_back({tileCenter(a.to), 0.f, false});
        snd_.play(Sfx::Shot, 55.f);
    }
    if (!a.countered && a.t >= a.hitAt + 0.16f) {
        a.countered = true;
        hpOverride_[a.unit] = std::max(0, a.hpA - a.b);
        if (a.b > 0) {
            floaters_.push_back({tileCenter(a.from), "-" + std::to_string(a.b), sf::Color(255, 160, 60), 0.f});
            booms_.push_back({tileCenter(a.from), 0.f, false});
            snd_.play(Sfx::Shot, 45.f);
        }
    }
}

std::vector<const GameScreen::Anim*> GameScreen::liveAnims() const {
    std::vector<const Anim*> out;
    if (anims_.empty()) return out;
    const Anim& f = anims_.front();
    for (const Anim& a : anims_) {
        if (&a != &f && (f.batch == 0 || a.batch != f.batch)) break;
        if (a.started && a.t < a.dur) out.push_back(&a);
    }
    return out;
}

int GameScreen::liveAttacks() const {
    int n = 0;
    for (const Anim* a : liveAnims())
        if (a->kind == Ev::Attack) ++n;
    return n;
}

}  // namespace im
