#pragma once
// MapCamera: which part of the map is on screen, and how large. Zoom 1 shows the whole map; above
// that the map is larger than its area and scrolls.

#include <SFML/Graphics.hpp>

#include "core/Geometry.hpp"

namespace im {

struct Input;
class Map;
class Ui;

class MapCamera {
public:
    explicit MapCamera(const Ui& ui) : ui_(ui) {}

    // Fits the map into `area` (UI units). Call every frame, and before anything below.
    void place(sf::FloatRect area, const Map& map);

    void showAll() { zoom_ = 1.f; }
    void lookAt(P tile);       // `tile` in the middle, at a comfortable size
    void bringIntoView(P p);   // scrolls if p is out of view
    void zoomBy(float factor);
    void zoomBy(float factor, sf::Vector2f about);  // `about` (UI units) stays where it is on screen
    void fit();                // zooms out to the whole map
    // Zoom, scroll and drag input. `mayGrab`: a button pressed now would take hold of the map. False if the
    // player tried to move the map while all of it is in view.
    bool handleInput(const Input& in, bool mayGrab, float dt);
    // Is the left button dragging the map, or just letting go of it? Then its release is not a click.
    bool isDragged() const { return dragged_ && dragButton_ == 0; }

    float zoom() const { return zoom_; }
    bool isZoomedIn() const { return zoom_ > 1.f; }
    bool canZoomIn() const { return zoom_ < maxZoom(); }
    sf::FloatRect area() const { return area_; }
    sf::Vector2f tileToUi(P p) const;     // the middle of a tile, in UI units
    P tileAt(sf::Vector2f mouse) const;   // the tile there, or kNoPos

    // For drawing.
    P firstTile() const { return first_; }  // the tiles in view, both included
    P lastTile() const { return last_; }
    bool inView(P p, int margin = 1) const;
    bool showsDetail() const { return detail_; }     // sprites; else the overview, one dot of colour a tile
    float scale() const { return scale_; }           // screen pixels per world pixel
    float canvasScale() const { return canvas_; }    // canvas pixels per world pixel
    sf::Vector2f origin() const { return origin_; }  // where the map's corner is, in screen pixels

private:
    void place();
    bool drag(const Input& in, bool mayGrab);
    void setZoom(float zoom, sf::Vector2f about);
    float fitScale() const;    // screen pixels per world pixel that show the whole map
    float normalZoom() const;  // tiles at a comfortable size
    float maxZoom() const;

    const Ui& ui_;
    sf::FloatRect area_;
    int mapW_ = 1;
    int mapH_ = 1;
    float zoom_ = 1.f;
    sf::Vector2f center_;  // the world pixel in the middle of the area
    sf::Vector2f origin_;
    float scale_ = 1.f;
    float canvas_ = 1.f;
    bool detail_ = true;
    P first_{0, 0}, last_{0, 0};
    int dragButton_ = -1;    // the mouse button that has hold of the map (0 left, 2 middle), or -1
    bool dragged_ = false;   // it has moved far enough not to be a click
    sf::Vector2f dragFrom_;  // where the mouse was when the map last moved
};

}  // namespace im
