#pragma once
// What the rules report: messages for the log, and events for the screen to animate.

#include <cstdint>
#include <string>
#include <vector>

#include "core/Geometry.hpp"

namespace im {

enum class MsgKind : uint8_t { Info, Good, Bad, Combat, Research, City };

struct Message {
    int turn = 0;
    int player = -1;  // -1 = news for everyone
    MsgKind kind = MsgKind::Info;
    std::string text;
    P where = kNoPos;
};

// What happened, in order, so the screen can animate it.
enum class Ev : uint8_t { Move, Attack, Destroyed, Claim, Recruit, Built, Unlocked, Eliminated, GameOver, TurnStart, Board, Unload, MineOpened, MineFactory };

struct GameEvent {
    Ev kind = Ev::Move;
    int player = -1;
    int unit = -1;   // acting unit id (Destroyed: the unit that died)
    int other = -1;  // Attack: target unit id; Destroyed/Unlocked: unit type; Claim/Recruit/Built: city id; Board/Unload: transport id; MineOpened/MineFactory: mine
    P from = kNoPos;
    P to = kNoPos;
    std::vector<P> path;  // Move: every tile from start to end
    int a = 0;            // Attack: damage dealt; Claim: previous owner; Built: building; TurnStart: income; Board: unit type
    int b = 0;            // Attack: counter damage; Board: HP
    int hpA = 0;          // Attack: hp before the fight (attacker, defender)
    int hpB = 0;
};

}  // namespace im
