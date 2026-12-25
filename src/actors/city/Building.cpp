#include "actors/city/Building.hpp"

namespace im {

Building::~Building() = default;

int Building::extraTax(int) const { return 0; }
int Building::researchPerTurn(const City&) const { return 0; }
int Building::defenseBonusPct() const { return 0; }
int Building::healPerTurn() const { return 0; }
int Building::radarRange() const { return 0; }
bool Building::allowsVehicles() const { return false; }
void Building::onBuilt(Game&, City&) const {}

}  // namespace im
