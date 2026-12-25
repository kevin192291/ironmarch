#pragma once

#include <map>
#include <string>
#include <vector>

#include "ui/dialogs/Dialog.hpp"

namespace im {

class City;

// A city: what it gives, who is inside, what it has built and can build, and recruiting. Cities of others are
// shown read-only.
class CityDialog final : public Dialog {
public:
    CityDialog(GameScreen& screen, int city) : Dialog(screen), city_(city) {}
    const char* name() const override { return "city"; }
    void draw() override;
    sf::Vector2f rowOf(int unit) const override;
    sf::Vector2f listCenter() const override { return list_.getCenter(); }

private:
    // Each draws one part of the window. `y` is where it starts, and what it returns is where the next part starts.
    void drawSummary(const City& c, float y);
    float drawGarrison(float y);
    float drawAttackTogether(float y);  // one button for each kind with several ready units here
    void drawNotes(const City& c, float y, bool squads);
    void drawBuildings(City& c);
    void drawRecruits(City& c);
    void drawHowToTake(const City& c);
    void drawBottomButtons();
    void build(City& c, int building);
    void showNeighbour(int direction);

    int city_;
    // Worked out anew each frame.
    sf::FloatRect inside_;           // the window without its frame
    std::vector<int> units_;         // the units in the city
    std::string owner_;
    bool mine_ = false;
    bool canOrder_ = false;
    bool close_ = false;
    int volleyLead_ = -1;            // aim with this unit's squad once the window has closed

    std::map<int, sf::FloatRect> rows_;  // by unit
    sf::FloatRect list_;
    int firstUnit_ = 0;              // shown in the list of units
    static int firstRecruit_;        // shown in the recruit list; remembered from one city to the next
};

}  // namespace im
