#pragma once
// UnitCatalog: every kind of unit the game knows, one prototype object per UnitType. The
// prototype answers questions about its kind before any unit of it exists (the recruit list,
// research, the AI's shopping), and create() makes new units of it.

#include <functional>
#include <memory>
#include <vector>

#include "actors/units/Unit.hpp"

namespace im {

class UnitCatalog {
public:
    // The one catalog (it has no state that changes).
    static const UnitCatalog& instance();

    int size() const { return static_cast<int>(prototypes_.size()); }
    bool isValid(int type) const { return type >= 0 && type < size(); }

    // The prototype of `type`: a unit of that class owned by nobody, standing nowhere.
    const Unit& kind(int type) const;

    // A new unit at full health, ready for orders.
    std::unique_ptr<Unit> create(int type, int id, int owner, P pos) const;

private:
    UnitCatalog();
    template <class T>
    void add();

    using Factory = std::function<std::unique_ptr<Unit>(int id, int owner, P pos)>;
    std::vector<std::unique_ptr<Unit>> prototypes_;
    std::vector<Factory> factories_;
};

// Shorthand: UnitCatalog::instance().kind(type). For example unitKind(U_Artillery).maxRange().
inline const Unit& unitKind(int type) { return UnitCatalog::instance().kind(type); }

}  // namespace im
