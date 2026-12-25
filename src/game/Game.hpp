#pragma once
// Game state and rules. No graphics in here: the screen reads the state and the
// event list, and calls the action methods.

#include <string>
#include <vector>

#include "actors/city/BuildingCatalog.hpp"
#include "actors/city/City.hpp"
#include "actors/units/UnitCatalog.hpp"
#include "actors/units/UnitRoster.hpp"
#include "core/Geometry.hpp"
#include "core/Random.hpp"
#include "game/AttackResults.hpp"
#include "game/GameEvent.hpp"
#include "game/GameSettings.hpp"
#include "game/MoveMap.hpp"
#include "game/Player.hpp"
#include "world/MapGen.hpp"

namespace im {

// The methods are spread over files by subject: GameSetup, GameMovement, GameCombat, GameTransport, GameEconomy
// and GameTurns; Game.cpp has the lookups.
class Game {
public:
    GameSettings settings;
    Map map;
    std::vector<Player> players;
    UnitRoster units;          // every unit on the map, in the order they were raised
    std::vector<City> cities;  // never removed: id == index
    std::vector<Mine> mines;   // never removed: id == index
    std::vector<Message> log;
    std::vector<GameEvent> events;
    int turn = 1;
    int current = 0;
    int nextUnitId = 1;
    bool placing = false;  // before the first turn: `current` is choosing where to found their capital
    bool over = false;
    int winner = -1;
    std::string overReason;
    Rng rng;

    // A game on a new random map (settings.mapW, mapH and seed), or on the map given.
    bool newGame(const GameSettings& s);
    bool newGame(const GameSettings& s, const MapData& data);
    // Can a capital stand here: open land, clear of other cities, that a road can reach?
    bool canFoundBase(P p, std::string* why = nullptr) const;
    // While `placing`: founds the current player's capital. After the last person's, the computer
    // players take their places (as many as the map has room for) and the first turn starts.
    bool foundBase(P p);

    // lookups
    Player& player(int id) { return players[static_cast<size_t>(id)]; }
    const Player& player(int id) const { return players[static_cast<size_t>(id)]; }
    Unit* unit(int id);
    const Unit* unit(int id) const;
    // The strongest unit on the tile (cities can hold several); ground units come before aircraft.
    Unit* unitAt(P p);
    const Unit* unitAt(P p) const;
    // The unit `viewer` would pick out on the tile: their own first, and none they cannot see.
    const Unit* unitAt(P p, int viewer) const;
    const Unit* groundUnitAt(P p) const;  // the strongest unit there that is not an aircraft: it holds the tile
    std::vector<int> unitsAt(P p) const;  // ids of every unit on the tile, ground units first, strongest first
    std::vector<int> unitsAt(P p, int viewer) const;  // only the ones `viewer` can see
    int countAt(P p) const;
    // Can player `pid` see this unit? Always, except enemy stealth aircraft out of reach of their Radars.
    bool canSee(int pid, const Unit& u) const { return canSeeAt(pid, u, u.pos()); }
    bool canSeeAt(int pid, const Unit& u, P where) const;  // the same, if it were at `where`
    // Can `a` attack `d` at all: an enemy it can see, of a kind its weapons can hit?
    bool isEnemyTarget(const Unit& a, const Unit& d) const;
    // The unit on `target` that defends best against `a` attacking from `from`.
    const Unit* defenderAt(const Unit& a, P from, P target) const;
    City* city(int id);
    const City* city(int id) const;
    City* cityAt(P p);
    const City* cityAt(P p) const;
    Mine* mineAt(P p);
    const Mine* mineAt(P p) const;
    int countCities(int pid) const;
    int countUnits(int pid) const;

    // movement and combat
    MoveMap moveMap(const Unit& u) const;
    int defensePct(P p) const;
    int defensePct(const Unit& u, P p) const;  // the same for this unit: aircraft get no cover
    std::vector<P> attackTargets(const Unit& u) const;
    std::vector<P> attackTargets(const Unit& u, const MoveMap& mm) const;
    P attackSpot(const Unit& u, P target) const;
    P attackSpot(const Unit& u, P target, const MoveMap& mm) const;
    AttackPreview preview(const Unit& a, P from, const Unit& d) const;
    bool canAct(const Unit& u) const;  // can still move or attack this turn
    // Should the player still give it an order? Not once it has moved with nothing to attack or unload
    // (it may go on with the points it has left), nor while it is a Truck working a mine.
    bool wantsOrders(const Unit& u) const;
    int readyUnits(int pid) const;  // how many want orders

    // actions for the current player; each returns false if not allowed
    bool move(int uid, P dest);
    bool attack(int uid, P target);
    // Group attack: the ready units of the same type sharing a tile with `u` (a city garrison), healthiest first, u included.
    std::vector<int> squad(const Unit& u) const;
    // Every unit of uid's squad attacks `target` in turn, until no enemy is left on that tile. The rest stay ready.
    VolleyResult volley(int uid, P target);
    VolleyResult previewVolley(int uid, P target) const;  // the same, worked out on a copy: nothing changes
    bool wait(int uid);

    // transports: ground units board on the transport's tile or from beside it (or by moving onto it)
    const Unit* transportFor(const Unit& u) const;  // one `u` can board right now, or null
    std::vector<int> boardable(const Unit& transport) const;  // units ready to board it, as many as fit
    bool board(int uid, int transportId);
    // Where a unit aboard can walk to from the transport, with the movement it has left this turn. In one of the
    // owner's cities that includes the city itself, for free.
    MoveMap unloadMap(const Unit& transport, const Unit& passenger) const;
    bool canUnload(const Unit& transport) const;  // can anyone aboard get off?
    // Sends a unit aboard to a tile of its unloadMap(). It can go on from there with what it has left.
    bool unload(int transportId, int passenger, P dest);
    bool disband(int uid);

    // mines: a Bulldozer opens one, then a Truck stationed on it brings in its credits every turn
    int openableMine(const Unit& u) const;        // the closed mine `u` could open from where it is, or -1
    bool openMine(int uid);                       // takes the rest of its turn
    const Mine* workedMine(const Unit& u) const;  // the open mine this Truck is stationed on, or null
    const Unit* truckAt(const Mine& m) const;     // the Truck working it, or null
    // The player whose Truck works a mine may add a factory to it. It stays, whoever works the mine later.
    bool canBuildMineFactory(int mine, std::string* why = nullptr) const;
    bool buildMineFactory(int mine);

    // cities
    P spawnTile(const City& c, int type) const;
    bool canRecruit(const City& c, int type, std::string* why = nullptr) const;
    bool recruit(int cityId, int type);
    bool canBuild(const City& c, int b, std::string* why = nullptr) const;
    bool build(int cityId, int b);
    // A University was just built for `pid`: it discovers a unit type (the player picks which).
    void grantBreakthrough(int pid);

    // economy and research
    int income(int pid) const;
    int researchPerTurn(int pid) const;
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
    bool holdsOwnUnit(int pid, P p) const;  // does `pid` have any unit on the tile?
    void eliminate(int pid, int by);
    void checkVictory();
    void finishByScore(const std::string& reason);
    void advanceResearch(Player& p);  // unlock whatever the stored points pay for
    void unlockUnit(Player& p, int type, const std::string& how);
    void foundCapital(int pid, P p);
    void placeRivals(int from);  // finds places for players `from` and up, then starts the game
    bool openForBase(P p) const;  // canFoundBase() without the road
    Game sandbox(P around) const;  // a copy of the board near a tile for working things out (without the message log)
    CityNames names_;
    int incomePct(const Player& p) const;
};

}  // namespace im
