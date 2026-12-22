#include "actors/units/UnitRoster.hpp"

namespace im {

UnitRoster::UnitRoster(const UnitRoster& other) {
    units_.reserve(other.units_.size());
    for (const auto& u : other.units_) units_.push_back(u->clone());
}

UnitRoster& UnitRoster::operator=(const UnitRoster& other) {
    if (this != &other) {
        UnitRoster copy(other);
        *this = std::move(copy);
    }
    return *this;
}

Unit& UnitRoster::add(std::unique_ptr<Unit> unit) {
    units_.push_back(std::move(unit));
    return *units_.back();
}

Unit* UnitRoster::find(int id) {
    for (auto& u : units_)
        if (u->id() == id) return u.get();
    return nullptr;
}

const Unit* UnitRoster::find(int id) const {
    for (const auto& u : units_)
        if (u->id() == id) return u.get();
    return nullptr;
}

void UnitRoster::remove(int id) {
    std::erase_if(units_, [&](const std::unique_ptr<Unit>& u) { return u->id() == id; });
}

}  // namespace im
