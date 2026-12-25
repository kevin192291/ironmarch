// Game: the end of one turn and the start of the next, and how a game is won.

#include "game/Game.hpp"

#include <algorithm>

#include "game/GameText.hpp"

namespace im {

void Game::endTurn() {
    if (over || placing) return;
    const int n = static_cast<int>(players.size());
    int next = current;
    for (int k = 0; k < n; ++k) {
        next = (next + 1) % n;
        if (player(next).alive) break;
    }
    if (next <= current) {
        ++turn;
        // Open mines go on working without a Truck: the credits pile up there.
        for (Mine& m : mines) {
            if (!m.open) continue;
            bool worked = false;
            units.eachAt(m.pos, [&](const Unit& u) { worked = worked || u.haulsFromMines(); });
            if (!worked) m.stock = std::min(m.stock + m.yield(), m.yield() * kMineStockTurns);
        }
        if (settings.turnLimit > 0 && turn > settings.turnLimit) {
            finishByScore("The final turn has passed.");
            return;
        }
    }
    current = next;
    startTurn();
}

void Game::startTurn() {
    Player& p = player(current);
    for (Unit* owned : units.ownedBy(current)) {
        Unit& u = *owned;
        const City* c = cityAt(u.pos());
        const int heal = c && c->isOwnedBy(current) ? c->healPerTurn() : 0;
        u.readyForTurn();
        u.heal(heal);
        for (const auto& passenger : u.cargo()) {
            passenger->readyForTurn();
            passenger->heal(heal);
        }
    }
    const int inc = income(current);
    p.money += inc;
    for (const Unit* u : units.ownedBy(current)) {
        Mine* m = workedMine(*u) ? mineAt(u->pos()) : nullptr;
        if (!m || m->stock == 0) continue;
        p.money += m->stock;
        addMessage(p.id, MsgKind::Good, "Our Truck brought in the " + std::to_string(m->stock) + " credits waiting at the " + lower(m->name()) + ".", m->pos);
        m->stock = 0;
    }
    for (; p.breakthroughs > 0; --p.breakthroughs) {
        p.pickResearch();
        if (p.research < 0) break;
        unlockUnit(p, p.research, "Your new University finished the ");
    }
    p.breakthroughs = 0;
    p.rp += researchPerTurn(current);
    advanceResearch(p);
    GameEvent e;
    e.kind = Ev::TurnStart;
    e.player = current;
    e.a = inc;
    events.push_back(e);
}

void Game::checkVictory() {
    if (over) return;
    int alive = 0, last = -1;
    bool humanAlive = false, anyHuman = false;
    for (const Player& p : players) {
        if (p.human) anyHuman = true;
        if (!p.alive) continue;
        ++alive;
        last = p.id;
        if (p.human) humanAlive = true;
    }
    if (alive <= 1) {
        over = true;
        winner = last;
        overReason = last >= 0 ? "The " + player(last).empire + " rules the land." : "No one is left.";
        GameEvent e;
        e.kind = Ev::GameOver;
        e.player = winner;
        events.push_back(e);
        return;
    }
    if (anyHuman && !humanAlive) finishByScore("Every player's empire has fallen.");
}

void Game::finishByScore(const std::string& reason) {
    over = true;
    winner = -1;
    int best = -1;
    for (const Player& p : players) {
        if (!p.alive) continue;
        const int s = computeScore(p.id);
        if (s > best) {
            best = s;
            winner = p.id;
        }
    }
    overReason = reason;
    GameEvent e;
    e.kind = Ev::GameOver;
    e.player = winner;
    events.push_back(e);
}

int Game::computeScore(int pid) const {
    const Player& p = player(pid);
    int s = p.kills * 2;
    for (const City& c : cities) {
        if (c.owner() != pid) continue;
        s += 10 + 5 * c.size() + 5 * c.buildingCount();
    }
    for (const Unit* u : units.ownedBy(pid)) {
        s += u->cost() / 10;
        for (const auto& passenger : u->cargo()) s += passenger->cost() / 10;
    }
    for (int t = 0; t < U_Count; ++t)
        if (p.knows(t) && unitKind(t).researchCost() > 0) s += 5;
    if (over && winner == pid) s += 100;
    return s;
}

}  // namespace im
