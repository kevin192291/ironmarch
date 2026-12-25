#pragma once
// UnitOrders: carries out the player's orders to the selected unit. The map modes, the side panel and the
// keys all call these, so an order works and explains itself the same way wherever it came from.

#include <vector>

#include "core/Geometry.hpp"
#include "ui/ScreenPart.hpp"

namespace im {

class UnitOrders final : public ScreenPart {
public:
    using ScreenPart::ScreenPart;

    void move(P tile);
    void attack(P tile);
    void volley(P tile);  // the unit's whole squad attacks
    void finish();        // done for this turn

    void aim(bool together);        // starts attack mode; together: with the whole squad
    void toggleAim(bool together);  // the same, or stops if it is on already
    void stopAiming();

    void load();      // everyone beside the selected transport boards; or the selected unit boards one
    void openMine();
    const Unit* passenger(int id) const;       // aboard the selected transport, or null
    void chooseExit(int passenger);            // starts choosing where this unit aboard goes
    void nextPassenger();                      // the same with the next one aboard that can get off
    void unload(int passenger, P tile);

private:
    bool canGetOff(const Unit& passenger) const;
    void keepAiming(int type, P from, std::string& report);
};

}  // namespace im
