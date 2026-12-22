// GameScreen: selecting units and giving orders (move, attack, attack together), keys.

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

// ---------------------------------------------------------------- selection and orders

Unit* GameScreen::selected() {
    Unit* u = g_->unit(sel_);
    return (u && u->owner() == viewer_) ? u : nullptr;
}

void GameScreen::select(int uid) {
    const Unit* u = g_->unit(uid);
    if (!u) return;
    sel_ = uid;
    inspect_ = u->pos();
    disbandArmed_ = false;
    aiming_ = false;
    volley_ = false;
    reAim_ = 0;
    reSel_ = -1;
    snd_.play(Sfx::Select, 40.f);
}

void GameScreen::deselect() {
    sel_ = -1;
    disbandArmed_ = false;
    aiming_ = false;
    volley_ = false;
    reAim_ = 0;
    reSel_ = -1;
}

void GameScreen::setAiming(bool on, bool together) {
    Unit* su = selected();
    if (!on || !su) {
        aiming_ = false;
        volley_ = false;
        return;
    }
    const Unit& info = unitKind(su->type());
    if (!canCommand() || !g_->canAct(*su)) {
        snd_.play(Sfx::Error, 45.f);
        setStatus(std::string("The ") + info.name() + " has finished for this turn.");
        return;
    }
    if (info.maxRange() > 1 && su->hasMoved()) {
        snd_.play(Sfx::Error, 45.f);
        setStatus(std::string("The ") + info.name() + " has moved this turn: guns cannot fire after moving.");
        return;
    }
    const int n = static_cast<int>(g_->squad(*su).size());
    if (together && n < 2) {
        snd_.play(Sfx::Error, 45.f);
        setStatus(std::string("No other ready ") + info.name() + " here to attack with. Attack together works with several of one type in a city.");
        return;
    }
    aiming_ = true;
    volley_ = together;
    snd_.play(Sfx::Click, 40.f);
    const bool any = !g_->attackTargets(*su, g_->moveMap(*su)).empty();
    if (!any)
        setStatus(std::string("Attack: no enemy in range. The shaded area shows where the ") + info.name() + " can hit.");
    else if (together)
        setStatus("All " + std::to_string(n) + " " + plural(su->type(), n) + " aim together: click an enemy with a crosshair and they " +
                  (info.maxRange() > 1 ? "fire" : "attack") + " until it is destroyed. A: one at a time.");
    else
        setStatus("Attack: click an enemy marked with a crosshair. Esc or right-click goes back to moving.");
}

void GameScreen::computeZone(const Unit& u) {
    const Map& m = g_->map;
    zone_.assign(static_cast<size_t>(m.w * m.h), 0);
    const Unit& info = unitKind(u.type());
    if (info.maxRange() > 1) {
        // Guns hit a round area around where they stand, but not after moving.
        if (u.hasMoved()) return;
        for (int i = 0; i < m.w * m.h; ++i)
            if (u.canHit(u.pos(), m.pos(i))) zone_[static_cast<size_t>(i)] = 1;
        return;
    }
    // Everyone else hits the tiles next to anywhere it can still get to.
    auto mark = [&](P s) {
        for (const P d : kDirs4) {
            const P q = s + d;
            if (m.isLand(q) && q != u.pos()) zone_[static_cast<size_t>(m.index(q))] = 1;
        }
    };
    mark(u.pos());
    for (int i = 0; i < m.w * m.h; ++i)
        if (mm_.stop.size() == zone_.size() && mm_.stop[static_cast<size_t>(i)]) mark(m.pos(i));
}

void GameScreen::selectNext() {
    if (!canCommand()) return;
    std::vector<int> ids;
    for (const Unit& u : g_->units)
        if (u.owner() == viewer_ && g_->canAct(u)) ids.push_back(u.id());
    if (ids.empty()) {
        setStatus("All your units have acted. Press Enter or click End Turn.");
        deselect();
        return;
    }
    int pick = ids.front();
    for (int id : ids)
        if (id > sel_) {
            pick = id;
            break;
        }
    select(pick);
}

void GameScreen::clickTile(P t) {
    if (t == kNoPos) return;
    inspect_ = t;
    Game& g = *g_;
    Unit* su = selected();
    Unit* tu = g.unitAt(t);
    const City* tc = g.cityAt(t);
    if (!canCommand()) return;
    // Attack mode: clicks only fire. Clicking the unit itself, or another of yours, leaves it.
    if (aiming_ && su) {
        if (tu && tu->owner() != viewer_ && std::find(targets_.begin(), targets_.end(), t) != targets_.end()) {
            if (volley_) doVolley(t);
            else doAttack(t);
            return;
        }
        if (t == su->pos()) {
            setAiming(false);
            setStatus("Back to moving: click a blue tile.");
            return;
        }
        if (tu && tu->owner() == viewer_ && !tc) {
            if (g.canAct(*tu)) select(tu->id());
            return;
        }
        snd_.play(Sfx::Error, 45.f);
        const bool inZone = !zone_.empty() && zone_[static_cast<size_t>(g.map.index(t))];
        if (inZone) setStatus("No enemy there. Aim at an enemy marked with a crosshair.");
        else setStatus(std::string("Out of range: the ") + unitKind(su->type()).name() + " can only hit inside the shaded area.");
        return;
    }
    // With a unit selected: attack a red target, or move to a blue tile (your cities included).
    if (su && su->pos() != t) {
        if (tu && tu->owner() != viewer_ && std::find(targets_.begin(), targets_.end(), t) != targets_.end()) {
            doAttack(t);
            return;
        }
        if (mm_.canStop(g.map, t)) {
            doMove(t);
            return;
        }
    }
    // Any other click on a city opens the city window. Units inside are picked from its list.
    if (tc) {
        deselect();
        openCity(tc->id());
        return;
    }
    if (su && su->pos() == t) {
        deselect();
        return;
    }
    if (tu && tu->owner() == viewer_) {
        if (g.canAct(*tu)) select(tu->id());
        else {
            deselect();
            setStatus(std::string("This ") + unitKind(tu->type()).name() + " has finished for this turn.");
        }
        return;
    }
    if (su) {
        snd_.play(Sfx::Error, 45.f);
        if (tu && tu->owner() != viewer_) setStatus("That enemy is out of reach this turn.");
        else setStatus("Out of range: pick one of the blue tiles, or right-click to cancel.");
    }
}

void GameScreen::doMove(P t) {
    const int uid = sel_;
    if (!g_->move(uid, t)) {
        snd_.play(Sfx::Error, 45.f);
        return;
    }
    drainEvents();
    const Unit* u = g_->unit(uid);
    if (!u || u->isDone()) deselect();
    else setStatus("Moved. You can still attack a red target, or press Space to finish.");
}

void GameScreen::doAttack(P t) {
    if (!g_->attack(sel_, t)) {
        snd_.play(Sfx::Error, 45.f);
        return;
    }
    drainEvents();
    deselect();
}

void GameScreen::doVolley(P t) {
    const Unit* su = selected();
    if (!su) return;
    const int type = su->type();
    const P from = su->pos();
    const Unit* tu = g_->unitAt(t);
    const std::string targetName = tu ? "the " + unitLabel(tu->id()) : "the enemy";
    const VolleyResult r = g_->volley(sel_, t);
    if (r.shots == 0) {
        snd_.play(Sfx::Error, 45.f);
        return;
    }
    drainEvents(true);
    deselect();
    // Say what happened, then keep the rest of the squad ready to aim at the next enemy.
    const bool gun = unitKind(type).isRanged();
    std::string msg = std::to_string(r.shots) + " " + plural(type, r.shots) + (gun ? " fired" : " attacked");
    if (r.left == 0) msg += r.destroyed > 1 ? ": all " + std::to_string(r.destroyed) + " enemies there destroyed." : ": " + targetName + " is destroyed.";
    else if (r.destroyed > 0) msg += ": " + std::to_string(r.destroyed) + " destroyed, " + std::to_string(r.left) + " left there.";
    else msg += ": " + targetName + " is down to " + std::to_string(r.hpLeft) + " HP.";
    if (r.lost > 0) msg += " You lost " + std::to_string(r.lost) + (r.lost == 1 ? " unit." : " units.");
    std::vector<int> rest;
    for (const Unit& u : g_->units)
        if (u.owner() == viewer_ && u.type() == type && u.pos() == from && g_->canAct(u)) rest.push_back(u.id());
    if (!rest.empty()) {
        const Unit* next = g_->unit(g_->squad(*g_->unit(rest.front())).front());
        reSel_ = next->id();  // selected once the salvo has played
        inspect_ = from;
        const bool more = !g_->attackTargets(*next).empty();
        if (more) reAim_ = rest.size() >= 2 ? 2 : 1;
        msg += " " + std::to_string(rest.size()) + " still ready" + (more ? ": pick the next target." : ".");
    }
    setStatus(msg);
}

void GameScreen::requestEndTurn() {
    if (!canCommand()) return;
    if (g_->readyUnits(viewer_) > 0) dlg_ = Dlg::ConfirmEnd;
    else endTurnNow();
}

void GameScreen::endTurnNow() {
    deselect();
    g_->endTurn();
    drainEvents();
}

void GameScreen::quickSave() {
    if (saveToFile(*g_, savePath("quicksave"))) setStatus("Game saved. F9 loads it.");
    else setStatus("Could not save the game!");
}

void GameScreen::recordHallOfFame() {
    const std::time_t now = std::time(nullptr);
    char date[32];
    std::strftime(date, sizeof(date), "%Y-%m-%d", std::localtime(&now));
    const char* diff[] = {"Easy", "Normal", "Hard"};
    for (const Player& p : g_->players) {
        if (!p.human) continue;
        HofEntry e;
        e.score = g_->computeScore(p.id);
        e.name = p.name;
        e.empire = p.empire;
        e.outcome = g_->winner == p.id ? "Victory" : (p.alive ? "Survived" : "Defeated");
        e.turn = std::min(g_->turn, g_->settings.turnLimit > 0 ? g_->settings.turnLimit : g_->turn);
        e.date = date;
        e.details = std::string(diff[static_cast<int>(g_->settings.difficulty)]) + ", " + std::to_string(g_->map.w) + "x" +
                    std::to_string(g_->map.h) + ", " + std::to_string(g_->players.size() - 1) + " rivals";
        const int rank = addToHallOfFame(e);
        if (p.id == viewer_) hofNote_ = rank > 0 ? "Entered the Hall of Fame at rank #" + std::to_string(rank) + "!" : "";
    }
}

void GameScreen::handleKeys() {
    for (K k : in_->keys) {
        switch (k) {
            case K::Enter: requestEndTurn(); break;
            case K::Space:
                if (Unit* u = selected(); u && canCommand()) {
                    g_->wait(u->id());
                    deselect();
                }
                break;
            case K::N:
            case K::Tab: selectNext(); break;
            case K::R:
            case K::T: dlg_ = Dlg::Research; break;
            case K::H:
            case K::F1: dlg_ = Dlg::Help; break;
            case K::C: {
                const Unit* u = selected();
                const City* c = g_->cityAt(u ? u->pos() : inspect_);
                if (c && c->owner() == viewer_ && humanTurn()) openCity(c->id());
                break;
            }
            case K::A:
                // A: aim with this unit alone (or stop aiming). G: aim with all of its kind in the city.
                if (selected()) setAiming(!(aiming_ && !volley_), false);
                break;
            case K::G:
                if (selected()) setAiming(!(aiming_ && volley_), true);
                break;
            case K::Escape:
                if (aiming_) setAiming(false);
                else if (sel_ >= 0) deselect();
                else dlg_ = Dlg::Menu;
                break;
            case K::F5: quickSave(); break;
            case K::F9: pending_ = Action::LoadQuick; break;
            case K::M:
                snd_.muted = !snd_.muted;
                setStatus(snd_.muted ? "Sound off." : "Sound on.");
                break;
            default: break;
        }
    }
}

}  // namespace im
