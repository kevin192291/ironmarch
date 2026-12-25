#include "actors/city/City.hpp"

#include <algorithm>
#include <utility>

#include "actors/city/BuildingCatalog.hpp"

namespace im {

City::City(int id, std::string name, P pos, int size) : Actor(id, kNeutral, pos), name_(std::move(name)), size_(size) {}

const char* City::sizeName() const {
    switch (size_) {
        case 1: return "Village";
        case 2: return "Town";
        case 3: return "City";
        default: return "Capital";
    }
}

void City::foundCapital(int player) {
    setOwner(player);
    capital_ = true;
    addBuilding(B_Factory);
}

int City::buildingCount() const { return static_cast<int>(std::count(has_.begin(), has_.end(), true)); }

std::vector<const Building*> City::buildings() const {
    std::vector<const Building*> out;
    for (int b = 0; b < B_Count; ++b)
        if (has_[static_cast<size_t>(b)]) out.push_back(&buildingKind(b));
    return out;
}

int City::baseTax() const {
    static const int kTax[] = {0, 3, 6, 10, 20};
    return kTax[std::clamp(size_, 0, 4)];
}

int City::tax() const {
    const int base = baseTax();
    int sum = base;
    for (const Building* b : buildings()) sum += b->extraTax(base);
    return sum;
}

int City::research() const {
    int sum = 0;
    for (const Building* b : buildings()) sum += b->researchPerTurn(*this);
    return sum;
}

int City::defensePct() const {
    int pct = kDefensePct;
    for (const Building* b : buildings()) pct += b->defenseBonusPct();
    return pct;
}

int City::healPerTurn() const {
    int heal = kHealPerTurn;
    for (const Building* b : buildings()) heal = std::max(heal, b->healPerTurn());
    return heal;
}

int City::radarRange() const {
    int range = 0;
    for (const Building* b : buildings()) range = std::max(range, b->radarRange());
    return range;
}

bool City::canRecruitVehicles() const {
    for (const Building* b : buildings())
        if (b->allowsVehicles()) return true;
    return false;
}

}  // namespace im
