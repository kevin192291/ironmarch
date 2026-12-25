// Game: money, mines, recruiting, building and research.

#include "game/Game.hpp"

#include "game/GameText.hpp"

namespace im {

int Game::openableMine(const Unit& u) const {
    if (!u.opensMines() || u.isDone()) return -1;
    auto closed = [&](P p) {
        const Mine* m = mineAt(p);
        return m && !m->open;
    };
    if (closed(u.pos())) return map.at(u.pos()).mine;
    for (P d : kDirs4)
        if (closed(u.pos() + d)) return map.at(u.pos() + d).mine;
    return -1;
}

bool Game::openMine(int uid) {
    Unit* u = unit(uid);
    if (over || !u || u->owner() != current) return false;
    const int id = openableMine(*u);
    if (id < 0) return false;
    Mine& m = mines[static_cast<size_t>(id)];
    m.open = true;
    u->finish();
    GameEvent e;
    e.kind = Ev::MineOpened;
    e.player = u->owner();
    e.unit = uid;
    e.other = id;
    e.to = m.pos;
    events.push_back(e);
    addMessage(u->owner(), MsgKind::Good, "The " + lower(m.name()) + " is open. It makes " + std::to_string(m.yield()) + " credits a turn: station a Truck on it to bring them in.", m.pos);
    return true;
}

const Mine* Game::workedMine(const Unit& u) const {
    if (!u.haulsFromMines()) return nullptr;
    const Mine* m = mineAt(u.pos());
    return m && m->open ? m : nullptr;
}

const Unit* Game::truckAt(const Mine& m) const {
    const Unit* truck = nullptr;
    units.eachAt(m.pos, [&](const Unit& u) {
        if (!truck && workedMine(u)) truck = &u;
    });
    return truck;
}

bool Game::canBuildMineFactory(int mine, std::string* why) const {
    auto fail = [&](const char* m) {
        if (why) *why = m;
        return false;
    };
    if (mine < 0 || mine >= static_cast<int>(mines.size())) return fail("No such mine.");
    const Mine& m = mines[static_cast<size_t>(mine)];
    if (m.factory) return fail("Already built.");
    if (!m.open) return fail("A Bulldozer has to open the mine first.");
    const Unit* truck = truckAt(m);
    if (!truck || truck->owner() != current) return fail("Station one of your Trucks here first.");
    if (!player(current).canAfford(kMineFactoryCost)) return fail("Not enough credits.");
    return true;
}

bool Game::buildMineFactory(int mine) {
    if (over || !canBuildMineFactory(mine)) return false;
    Mine& m = mines[static_cast<size_t>(mine)];
    player(current).money -= kMineFactoryCost;
    m.factory = true;
    GameEvent e;
    e.kind = Ev::MineFactory;
    e.player = current;
    e.other = mine;
    e.to = m.pos;
    events.push_back(e);
    addMessage(current, MsgKind::City, "The " + lower(m.name()) + " has a factory now and makes " + std::to_string(m.yield()) + " credits a turn.", m.pos);
    return true;
}

P Game::spawnTile(const City& c, int /*type*/) const {
    // New units always appear inside the city: your cities hold any number of units.
    if (const Unit* o = groundUnitAt(c.pos()); o && o->owner() != c.owner()) return kNoPos;
    return c.pos();
}

bool Game::canRecruit(const City& c, int type, std::string* why) const {
    auto fail = [&](const char* m) {
        if (why) *why = m;
        return false;
    };
    if (c.owner() < 0) return fail("Not your city.");
    const Player& p = player(c.owner());
    const Unit& info = unitKind(type);
    if (!p.knows(type)) return fail("Research it at a University first.");
    if (info.needsFactory() && !c.canRecruitVehicles()) return fail("Needs a Factory in this city.");
    if (p.money < info.cost()) return fail("Not enough credits.");
    if (spawnTile(c, type) == kNoPos) return fail("No room to place the unit.");
    return true;
}

bool Game::recruit(int cityId, int type) {
    City* c = city(cityId);
    if (over || !c || c->owner() != current || !canRecruit(*c, type)) return false;
    Player& p = player(c->owner());
    p.money -= unitKind(type).cost();
    // Bought units are ready for orders at once.
    const Unit& u = units.add(UnitCatalog::instance().create(type, nextUnitId++, c->owner(), spawnTile(*c, type)));
    GameEvent e;
    e.kind = Ev::Recruit;
    e.player = c->owner();
    e.unit = u.id();
    e.other = c->id();
    e.to = u.pos();
    events.push_back(e);
    addMessage(p.id, MsgKind::City, c->name() + " recruited " + article(unitKind(type).name()) + " " + unitKind(type).name() + ". It is ready for orders.", u.pos());
    return true;
}

bool Game::canBuild(const City& c, int b, std::string* why) const {
    auto fail = [&](const char* m) {
        if (why) *why = m;
        return false;
    };
    if (c.owner() < 0) return fail("Not your city.");
    if (c.has(b)) return fail("Already built.");
    if (player(c.owner()).money < buildingKind(b).cost()) return fail("Not enough credits.");
    return true;
}

bool Game::build(int cityId, int b) {
    City* c = city(cityId);
    if (over || !c || c->owner() != current || !canBuild(*c, b)) return false;
    const Building& building = buildingKind(b);
    player(c->owner()).money -= building.cost();
    c->addBuilding(building.type());
    GameEvent e;
    e.kind = Ev::Built;
    e.player = c->owner();
    e.other = c->id();
    e.to = c->pos();
    e.a = b;
    events.push_back(e);
    addMessage(c->owner(), MsgKind::City, c->name() + " built a " + building.name() + ".", c->pos());
    building.onBuilt(*this, *c);
    return true;
}

int Game::incomePct(const Player& p) const {
    if (p.human) return 100;
    switch (settings.difficulty) {
        case Difficulty::Easy: return 80;
        case Difficulty::Hard: return 125;
        default: return 100;
    }
}

int Game::income(int pid) const {
    int sum = 0;
    for (const City& c : cities)
        if (c.owner() == pid) sum += c.tax();
    for (const Unit* u : units.ownedBy(pid))
        if (const Mine* m = workedMine(*u)) sum += m->yield();
    return sum * incomePct(player(pid)) / 100;
}

int Game::researchPerTurn(int pid) const {
    int sum = 0;
    for (const City& c : cities)
        if (c.owner() == pid) sum += c.research();
    return sum;
}

void Game::setResearch(int pid, int type) {
    if (pid >= 0 && pid < static_cast<int>(players.size()) && player(pid).canResearch(type)) player(pid).research = type;
}

void Game::grantBreakthrough(int pid) {
    // A new University discovers one unit at once (the player picks which in the Research window),
    // then makes research points every turn.
    Player& p = player(pid);
    ++p.breakthroughs;
    p.pickResearch();
    if (!p.human && p.research >= 0) useBreakthrough(p.id, p.research);
}

bool Game::useBreakthrough(int pid, int type) {
    if (pid < 0 || pid >= static_cast<int>(players.size())) return false;
    Player& p = player(pid);
    if (p.breakthroughs <= 0 || !p.canResearch(type)) return false;
    --p.breakthroughs;
    const int was = p.research;
    unlockUnit(p, type, "Your new University discovered the ");
    if (was != type && was >= 0 && p.canResearch(was)) p.research = was;  // keep working on what was chosen
    return true;
}

void Game::unlockUnit(Player& p, int t, const std::string& how) {
    p.learn(t);
    GameEvent e;
    e.kind = Ev::Unlocked;
    e.player = p.id;
    e.other = t;
    events.push_back(e);
    p.pickResearch();
    addMessage(p.id, MsgKind::Research,
               how + unitKind(t).name() + "! Recruit it in a city" + (unitKind(t).needsFactory() ? " with a Factory." : ".") +
                   (p.research >= 0 ? std::string(" Next research: ") + unitKind(p.research).name() + " (R to change)." : ""));
}

void Game::advanceResearch(Player& p) {
    p.pickResearch();
    while (p.research >= 0 && p.rp >= unitKind(p.research).researchCost()) {
        const int t = p.research;
        p.rp -= unitKind(t).researchCost();
        unlockUnit(p, t, "New unit: the ");
    }
    if (p.research < 0 && p.rp > 0) {
        // Nothing left to learn: the universities earn money instead.
        p.money += p.rp;
        p.rp = 0;
    }
}

}  // namespace im
