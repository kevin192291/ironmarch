#include "ui/UnitText.hpp"

#include <algorithm>

#include "game/Game.hpp"

namespace im {

std::string attackText(const Unit& kind) {
    if (kind.attack() <= 0) return "none";
    return std::to_string(kind.attack()) + (kind.isAntiAir() ? " vs air" : "");
}

std::string unitLine(int type) {
    const Unit& u = unitKind(type);
    std::string s = "Atk " + attackText(u) + "  Def " + std::to_string(u.defense()) + "  Move " + std::to_string(u.moves());
    if (u.isRanged()) s += "  Range " + std::to_string(u.minRange()) + "-" + std::to_string(u.maxRange());
    if (u.isAir()) s += "  Flies";
    if (u.capacity() > 0) s += "  Carries " + std::to_string(u.capacity());
    return s;
}

std::string plural(int type, int n) {
    std::string s = unitKind(type).name();
    if (n != 1 && !s.empty() && s.back() != 'y') s += 's';
    return s;
}

std::string researchEta(const Game& game, int pid, int type) {
    const Player& p = game.players[static_cast<size_t>(pid)];
    const int rpt = game.researchPerTurn(pid);
    if (type >= 0 && p.breakthroughs > 0) return "now";  // a University bought this turn discovers it at once
    if (type < 0 || rpt <= 0) return "";
    const int left = std::max(0, unitKind(type).researchCost() - p.rp);
    const int turns = std::max(1, (left + rpt - 1) / rpt);
    return turns == 1 ? "next turn" : std::to_string(turns) + " turns";
}

}  // namespace im
