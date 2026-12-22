#include "actors/city/buildings/Bank.hpp"

#include <string>

#include "actors/city/City.hpp"
#include "game/Game.hpp"

namespace im {

void Bank::onBuilt(Game& game, City& city) const {
    const int bonus = extraTax(city.baseTax());
    Player& owner = game.players[static_cast<size_t>(city.owner())];
    owner.money += bonus;
    game.addMessage(owner.id, MsgKind::City,
                    "The Bank in " + city.name() + " pays +" + std::to_string(bonus) + " credits now, and every turn.", city.pos());
}

}  // namespace im
