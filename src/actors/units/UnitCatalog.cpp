#include "actors/units/UnitCatalog.hpp"

#include <stdexcept>
#include <string>

#include "actors/units/types/AATank.hpp"
#include "actors/units/types/Artillery.hpp"
#include "actors/units/types/BattleTank.hpp"
#include "actors/units/types/Bazooka.hpp"
#include "actors/units/types/Bulldozer.hpp"
#include "actors/units/types/Drone.hpp"
#include "actors/units/types/Galaxy.hpp"
#include "actors/units/types/HeavyTank.hpp"
#include "actors/units/types/Helicopter.hpp"
#include "actors/units/types/Infantry.hpp"
#include "actors/units/types/LightJet.hpp"
#include "actors/units/types/LightTank.hpp"
#include "actors/units/types/Recon.hpp"
#include "actors/units/types/RocketLauncher.hpp"
#include "actors/units/types/StealthBomber.hpp"
#include "actors/units/types/StrikeJet.hpp"
#include "actors/units/types/Truck.hpp"
#include "actors/units/types/Warthog.hpp"

namespace im {

const UnitCatalog& UnitCatalog::instance() {
    static const UnitCatalog catalog;
    return catalog;
}

UnitCatalog::UnitCatalog() {
    // In UnitType order. A new kind of unit is added here and in UnitType.hpp.
    add<Infantry>();
    add<Recon>();
    add<Bazooka>();
    add<Artillery>();
    add<LightTank>();
    add<RocketLauncher>();
    add<BattleTank>();
    add<HeavyTank>();
    add<AATank>();
    add<Drone>();
    add<Helicopter>();
    add<LightJet>();
    add<StrikeJet>();
    add<Warthog>();
    add<StealthBomber>();
    add<Galaxy>();
    add<Truck>();
    add<Bulldozer>();
    if (size() != U_Count) throw std::logic_error("UnitCatalog: every UnitType needs a class");
}

template <class T>
void UnitCatalog::add() {
    auto prototype = std::make_unique<T>(0, kNeutral, kNoPos);
    if (prototype->type() != size())
        throw std::logic_error("UnitCatalog: " + prototype->name() + " is listed out of UnitType order");
    prototypes_.push_back(std::move(prototype));
    factories_.push_back([](int id, int owner, P pos) { return std::make_unique<T>(id, owner, pos); });
}

const Unit& UnitCatalog::kind(int type) const {
    if (!isValid(type)) throw std::out_of_range("UnitCatalog: no unit type " + std::to_string(type));
    return *prototypes_[static_cast<size_t>(type)];
}

std::unique_ptr<Unit> UnitCatalog::create(int type, int id, int owner, P pos) const {
    if (!isValid(type)) throw std::out_of_range("UnitCatalog: no unit type " + std::to_string(type));
    return factories_[static_cast<size_t>(type)](id, owner, pos);
}

}  // namespace im
