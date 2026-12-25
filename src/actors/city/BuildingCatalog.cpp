#include "actors/city/BuildingCatalog.hpp"

#include <stdexcept>
#include <string>

#include "actors/city/buildings/Bank.hpp"
#include "actors/city/buildings/Bunker.hpp"
#include "actors/city/buildings/Factory.hpp"
#include "actors/city/buildings/Hospital.hpp"
#include "actors/city/buildings/Radar.hpp"
#include "actors/city/buildings/University.hpp"

namespace im {

const BuildingCatalog& BuildingCatalog::instance() {
    static const BuildingCatalog catalog;
    return catalog;
}

BuildingCatalog::BuildingCatalog() {
    // In BuildingType order. A new kind of building is added here and in BuildingType.hpp.
    buildings_.push_back(std::make_unique<Factory>());
    buildings_.push_back(std::make_unique<Bank>());
    buildings_.push_back(std::make_unique<University>());
    buildings_.push_back(std::make_unique<Bunker>());
    buildings_.push_back(std::make_unique<Hospital>());
    buildings_.push_back(std::make_unique<Radar>());
    for (int i = 0; i < size(); ++i)
        if (buildings_[static_cast<size_t>(i)]->type() != i)
            throw std::logic_error(std::string("BuildingCatalog: ") + buildings_[static_cast<size_t>(i)]->name() +
                                   " is listed out of BuildingType order");
    if (size() != B_Count) throw std::logic_error("BuildingCatalog: every BuildingType needs a class");
}

const Building& BuildingCatalog::kind(int type) const {
    if (!isValid(type)) throw std::out_of_range("BuildingCatalog: no building type " + std::to_string(type));
    return *buildings_[static_cast<size_t>(type)];
}

}  // namespace im
