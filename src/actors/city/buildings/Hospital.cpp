#include "actors/city/buildings/Hospital.hpp"

#include <string>

#include "actors/city/City.hpp"
#include "game/Game.hpp"

namespace im {

void Hospital::onBuilt(Game& game, City& city) const {
    int treated = 0;
    for (Unit& u : game.units)
        if (u.pos() == city.pos() && u.isOwnedBy(city.owner()) && u.isHurt()) {
            u.heal(healPerTurn());
            ++treated;
        }
    if (treated > 0)
        game.addMessage(city.owner(), MsgKind::City,
                        "The Hospital in " + city.name() + " treated " + std::to_string(treated) +
                            (treated == 1 ? " unit" : " units") + " at once.",
                        city.pos());
}

}  // namespace im
