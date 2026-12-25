#pragma once
// Dialog: a window over the game screen. While one is open the map and the panels do not react.
//
// To add one: derive a class, draw it in draw() (which also handles its buttons), and open it with
// GameScreen::open<MyDialog>(). Close it from inside with dismiss().

#include "ui/ScreenPart.hpp"

namespace im {

class Dialog : public ScreenPart {
public:
    using ScreenPart::ScreenPart;

    virtual const char* name() const = 0;  // for tests: "city", "research", ...
    virtual void draw() = 0;
    virtual void closing() {}                              // called just before it goes away
    virtual bool closesOnEscape() const { return true; }

    // Where a row or box of its content was drawn (UI units), so tests can click it: {-1,-1} if it has none.
    virtual sf::Vector2f rowOf(int /*id*/) const { return {-1.f, -1.f}; }
    virtual sf::Vector2f listCenter() const { return {-1.f, -1.f}; }

    // The first frame of a window ignores keys: they were meant for what was there before.
    void setFresh(bool fresh) { fresh_ = fresh; }

protected:
    void dismiss();
    bool enterPressed() const;
    sf::FloatRect centered(float w, float h) const;  // that size in the middle, or as much as the screen has
    // The usual Close button in the lower right corner of the window's inside.
    bool closeButton(sf::FloatRect inside, const char* label = "Close");

private:
    bool fresh_ = true;
};

}  // namespace im
