#include "actors/city/buildings/University.hpp"

#include "actors/city/City.hpp"
#include "game/Game.hpp"

namespace im {

int University::researchPerTurn(const City& city) const { return 3 + 2 * city.size(); }

void University::onBuilt(Game& game, City& city) const { game.grantBreakthrough(city.owner()); }

}  // namespace im
