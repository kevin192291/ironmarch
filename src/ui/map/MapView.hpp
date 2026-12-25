#pragma once
// MapView: draws the map with everything on it, and passes clicks on it to the active map mode.
// Zoomed far out it changes to an overview: one dot of colour for each tile, city and unit.

#include <array>
#include <memory>
#include <string>
#include <vector>

#include "ui/ScreenPart.hpp"
#include "ui/map/MapCanvas.hpp"

namespace im {

class Animation;
class City;
struct Mine;

class MapView final : public ScreenPart {
public:
    explicit MapView(GameScreen& screen);

    void draw(sf::FloatRect area);  // and handles the mouse
    bool isOnMap(sf::Vector2f mouse) const;  // over the map itself, not the zoom buttons on it
    const std::string& hint() const { return hint_; }  // what a click would do, for the status bar

private:
    // The units' pictures, and the small labels that go over them.
    struct Units {
        struct Hp {
            sf::Vector2f pos;
            int hp;
        };
        struct Count {
            sf::Vector2f pos;
            int n;
        };
        Batch pictures;
        std::vector<Hp> hurt;
        std::vector<Count> stacks;  // units sharing a tile
        const sf::Vector2f* selected() const { return hasSelected ? &selectedPos : nullptr; }
        sf::Vector2f selectedPos;
        bool hasSelected = false;
    };
    using Live = std::vector<const Animation*>;

    void drawWorld();
    void drawTerrain();
    void buildOverview();
    void drawMines(Batch& batch) const;
    void drawCities(Batch& batch) const;
    void drawRanges(Batch& below, Batch& above);
    void collectUnits(Units& units, const Live& live) const;
    void addUnit(Units& units, const Unit& u, const Live& live, float lift = 0.f) const;
    void addUnitDot(Batch& batch, const Unit& u) const;
    void addSelectionCorners(Units& units) const;
    // A Truck at work is drawn small in a corner of its mine, so that the mine still shows.
    bool isAtWork(const Unit& u, const Live& live) const;
    void addTruckBadge(Units& units, const Unit& u) const;
    void addMineIcons(Batch& batch) const;  // a coin where a Truck brings in money, and factories
    void addBadges(Units& units) const;
    void drawLabels(const Units& units);
    void drawZoomButtons(sf::FloatRect area);
    void updateHint();
    void handleClicks(sf::FloatRect area);
    sf::Color ownerColor(int owner) const;

    MapCanvas canvas_;
    Batch terrain_;  // the tiles in view, kept until something changes
    std::array<int, 5> terrainFor_{};
    std::unique_ptr<sf::Texture> overview_;
    sf::FloatRect zoomBox_;  // the zoom buttons over the map's corner (UI units)
    std::string hint_;
};

}  // namespace im
