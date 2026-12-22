#pragma once
// The combat formula. Every attack, preview and AI estimate goes through here.

namespace im {

class Unit;

namespace combat {

// Damage `attacker` (with `attackerHp` health) deals to `defender`, who stands on ground giving
// `defensePct` extra defence. Always 1 to kMaxHp; the caller limits it to the defender's health.
//
//   attack  = attacker.attackAgainst(defender)
//   defence = defender.defense() * (100 + defensePct) / 100
//   damage  = round(12 * attack / (attack + defence) * attackerHp / 10)
int strike(const Unit& attacker, int attackerHp, const Unit& defender, int defensePct);

}  // namespace combat
}  // namespace im
