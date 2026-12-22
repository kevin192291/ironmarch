#pragma once
// BuildingCatalog: the one object of each Building class, by BuildingType.

#include <memory>
#include <vector>

#include "actors/city/Building.hpp"

namespace im {

class BuildingCatalog {
public:
    static const BuildingCatalog& instance();

    int size() const { return static_cast<int>(buildings_.size()); }
    bool isValid(int type) const { return type >= 0 && type < size(); }
    const Building& kind(int type) const;

private:
    BuildingCatalog();
    std::vector<std::unique_ptr<Building>> buildings_;
};

// Shorthand: BuildingCatalog::instance().kind(type). For example buildingKind(B_Bank).cost().
inline const Building& buildingKind(int type) { return BuildingCatalog::instance().kind(type); }

}  // namespace im
