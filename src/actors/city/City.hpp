#pragma once
// City: a town on the map. Neutral at first; a unit that walks in claims it for its owner. A city
// pays tax every turn, shelters and heals the units inside it (any number of them), recruits new
// units and can build each kind of Building once.

#include <array>
#include <string>
#include <vector>

#include "actors/Actor.hpp"
#include "actors/city/BuildingType.hpp"

namespace im {

class Building;

class City final : public Actor {
public:
    // Everything a city gives, before buildings.
    static constexpr int kDefensePct = 40;  // extra defence for the units inside
    static constexpr int kHealPerTurn = 2;  // HP the units inside heal at the start of their turn

    City() = default;
    City(int id, std::string name, P pos, int size);

    std::string name() const override { return name_; }

    // 1 village, 2 town, 3 city, 4 capital: bigger cities pay more tax.
    int size() const { return size_; }
    const char* sizeName() const;
    // A starting capital: where an empire began.
    bool isCapital() const { return capital_; }
    // Makes this city `player`'s starting capital, with a Factory.
    void foundCapital(int player);
    void markCapital() { capital_ = true; }  // for loading saved games

    // ---- buildings
    bool has(int b) const { return has_[static_cast<size_t>(b)]; }
    void addBuilding(int b) { has_[static_cast<size_t>(b)] = true; }
    int buildingCount() const;
    std::vector<const Building*> buildings() const;  // the ones it has, in BuildingType order

    // ---- what it gives its owner, buildings included
    int baseTax() const;     // credits a turn from its size alone
    int tax() const;         // credits a turn
    int research() const;    // research points a turn
    int defensePct() const;  // extra defence for the units inside
    int healPerTurn() const;
    int radarRange() const;  // tiles within which stealth aircraft show (0 = none)
    bool canRecruitVehicles() const;

private:
    std::string name_;
    int size_ = 1;
    bool capital_ = false;
    std::array<bool, B_Count> has_{};
};

}  // namespace im
