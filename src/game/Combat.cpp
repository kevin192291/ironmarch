#include "game/Combat.hpp"

#include <algorithm>
#include <cmath>

#include "actors/units/Unit.hpp"

namespace im::combat {

int strike(const Unit& attacker, int attackerHp, const Unit& defender, int defensePct) {
    const double atk = attacker.attackAgainst(defender) + attacker.exp();
    const double dfn = defender.defense() * (100 + defensePct) / 100.0;
    return std::clamp(static_cast<int>(std::lround(12.0 * atk / (atk + dfn) * attackerHp / 10.0)), 1, kMaxHp);
}

}  // namespace im::combat
