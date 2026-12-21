#pragma once
// Game state and rules. No graphics in here: the screen reads the state and the
// event list, and calls the action methods.

#include <array>
#include <string>
#include <vector>

#include "Core.hpp"
#include "Map.hpp"
#include "Rules.hpp"

namespace im {

enum class Difficulty : uint8_t { Easy, Normal, Hard };

struct GameSettings {
    int mapW = 34;
    int mapH = 22;
    int numPlayers = 4;
    int numHumans = 1;
    Difficulty difficulty = Difficulty::Normal;
    int turnLimit = 100;  // 0 = play until one empire is left
    uint64_t seed = 1;
    std::vector<std::string> humanNames;
    std::vector<int> humanColors;  // -1 = pick any free colour
};

struct Unit {
    int id = 0;
    int type = U_Infantry;
    int owner = 0;
    P pos;
    int hp = kMaxHp;
    bool moved = false;  // has used its move this turn
    bool done = false;   // has finished for this turn
    int kills = 0;
};

struct City {
    int id = 0;
    std::string name;
    int owner = kNeutral;
    P pos;
    int size = 1;
    bool hq = false;  // a starting capital
    std::array<bool, B_Count> has{};
    bool recruited = false;  // unused: recruiting has no per-turn limit any more (kept for the save format)
};

struct Player {
    int id = 0;
    std::string name;
    std::string empire;
    int color = 0;
    bool human = false;
    bool alive = true;
    int money = 0;
    int research = -1;  // unit type being researched
    int rp = 0;         // research points stored
    std::array<bool, U_Count> unlocked{};
    int kills = 0;
    int losses = 0;
    int claimed = 0;
    int eliminatedTurn = -1;
    int aiDoneTurn = -1;  // turn on which the AI finished its purchases
    int breakthroughs = 0;  // Universities bought since this player's last turn: each finishes a unit next turn
    std::string adjective() const;
};

enum class MsgKind : uint8_t { Info, Good, Bad, Combat, Research, City };

struct Message {
    int turn = 0;
    int player = -1;  // -1 = news for everyone
    MsgKind kind = MsgKind::Info;
    std::string text;
    P where = kNoPos;
};

// What happened, in order, so the screen can animate it.
enum class Ev : uint8_t { Move, Attack, Destroyed, Claim, Recruit, Built, Unlocked, Eliminated, GameOver, TurnStart };

struct GameEvent {
    Ev kind = Ev::Move;
    int player = -1;
    int unit = -1;   // acting unit id (Destroyed: the unit that died)
    int other = -1;  // Attack: target unit id; Destroyed: unit type; Claim/Recruit/Built: city id; Unlocked: unit type
    P from = kNoPos;
    P to = kNoPos;
    std::vector<P> path;  // Move: every tile from start to end
    int a = 0;            // Attack: damage dealt; Claim: previous owner; Built: building; TurnStart: income
    int b = 0;            // Attack: counter damage
    int hpA = 0;          // Attack: hp before the fight (attacker, defender)
    int hpB = 0;
};

// Where a unit can go this turn.
struct MoveMap {
    int w = 0;
    std::vector<int> cost;  // -1 = cannot reach
    std::vector<int> parent;
    std::vector<uint8_t> stop;  // 1 = may end its move here
    bool canStop(const Map& m, P p) const {
        return m.inBounds(p) && static_cast<size_t>(m.index(p)) < stop.size() && stop[static_cast<size_t>(m.index(p))] != 0;
    }
    std::vector<P> path(const Map& m, P dest) const;  // start..dest, empty if unreachable
};

struct AttackPreview {
    int dmg = 0;
    int counter = 0;
    bool kills = false;
    bool dies = false;
};

// What a group attack did (or would do).
struct VolleyResult {
    int squad = 0;      // units that could take part
    int shots = 0;      // attacks made
    int dmg = 0;        // damage dealt in all
    int destroyed = 0;  // enemy units destroyed
    int left = 0;       // enemy units still on the target tile
    int hpLeft = 0;     // HP of the strongest enemy left there
    int taken = 0;      // damage your units took from counter-attacks
    int lost = 0;       // your units destroyed by counter-attacks
};

class Game {
public:
    GameSettings settings;
    Map map;
    std::vector<Player> players;
    std::vector<Unit> units;
    std::vector<City> cities;  // never removed: id == index
    std::vector<Message> log;
    std::vector<GameEvent> events;
    int turn = 1;
    int current = 0;
    int nextUnitId = 1;
    bool over = false;
    int winner = -1;
    std::string overReason;
    Rng rng;

    bool newGame(const GameSettings& s);

    // lookups
    Unit* unit(int id);
    const Unit* unit(int id) const;
    Unit* unitAt(P p);              // the strongest unit on the tile (cities can hold several)
    const Unit* unitAt(P p) const;
    std::vector<int> unitsAt(P p) const;  // ids of every unit on the tile, strongest first
    int countAt(P p) const;
    // The unit on `target` that defends best against `a` attacking from `from`.
    const Unit* defenderAt(const Unit& a, P from, P target) const;
    City* city(int id);
    const City* city(int id) const;
    City* cityAt(P p);
    const City* cityAt(P p) const;
    int countCities(int pid) const;
    int countUnits(int pid) const;

    // movement and combat
    MoveMap moveMap(const Unit& u) const;
    int defensePct(P p) const;
    std::vector<P> attackTargets(const Unit& u) const;
    std::vector<P> attackTargets(const Unit& u, const MoveMap& mm) const;
    P attackSpot(const Unit& u, P target) const;
    P attackSpot(const Unit& u, P target, const MoveMap& mm) const;
    AttackPreview preview(const Unit& a, P from, const Unit& d) const;
    bool canAct(const Unit& u) const;  // can still move or attack this turn
    int readyUnits(int pid) const;

    // actions for the current player; each returns false if not allowed
    bool move(int uid, P dest);
    bool attack(int uid, P target);
    // Group attack: the ready units of the same type sharing a tile with `u` (a city garrison), healthiest first, u included.
    std::vector<int> squad(const Unit& u) const;
    // Every unit of uid's squad attacks `target` in turn, until no enemy is left on that tile. The rest stay ready.
    VolleyResult volley(int uid, P target);
    VolleyResult previewVolley(int uid, P target) const;  // the same, worked out on a copy: nothing changes
    bool wait(int uid);
    bool disband(int uid);

    // cities
    P spawnTile(const City& c, int type) const;
    bool canRecruit(const City& c, int type, std::string* why = nullptr) const;
    bool recruit(int cityId, int type);
    bool canBuild(const City& c, int b, std::string* why = nullptr) const;
    bool build(int cityId, int b);
    int cityIncome(const City& c) const;
    int cityResearch(const City& c) const;

    // economy and research
    int income(int pid) const;
    int researchPerTurn(int pid) const;
    bool canResearch(int pid, int type) const;
    void setResearch(int pid, int type);
    // Spend a University bought this turn: unlock `type` at once. False if none is waiting or it cannot be researched.
    bool useBreakthrough(int pid, int type);

    void endTurn();
    int computeScore(int pid) const;
    void addMessage(int pid, MsgKind kind, std::string text, P where = kNoPos);
    void rebuildDerived();

private:
    void startTurn();
    void claimCity(City& c, int pid);
    void removeUnit(int uid);
    void eliminate(int pid, int by);
    void checkVictory();
    void finishByScore(const std::string& reason);
    void pickResearch(Player& p);
    void advanceResearch(Player& p);  // unlock whatever the stored points pay for
    void unlockUnit(Player& p, int type, const std::string& how);
    std::string makeCityName();
    Game sandbox() const;  // a copy of the board for working things out (without the message log)
    int incomePct(const Player& p) const;
};

const char* empireName(int color);
// Can a unit of this type standing at `from` hit `to`? Guns reach a round area between their
// minimum and maximum range; everyone else hits the four neighbouring tiles.
bool inFireRange(int type, P from, P to);

}  // namespace im
