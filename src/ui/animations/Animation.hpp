#pragma once
// Animation: something that happened in the game, played on the map. The game changes at once; its
// events (GameEvent) are then played one after another by the AnimationPlayer.
//
//   Animation
//    ├─ MoveAnimation         a unit walks its path
//    ├─ AttackAnimation       a blow or a shell, and the blow struck back
//    ├─ DestroyedAnimation    a unit blows up
//    ├─ ClaimAnimation        a city changes hands
//    ├─ RecruitAnimation      a new unit appears
//    └─ BoardAnimation, UnloadAnimation
//
// To animate a new kind of event, derive a class and make it in AnimationPlayer::animationFor().

#include <string>

#include "game/Game.hpp"
#include "ui/ScreenPart.hpp"
#include "ui/map/MapCanvas.hpp"

namespace im {

class Animation : public ScreenPart {
public:
    Animation(GameScreen& screen, const GameEvent& event, float duration);

    // ---- what it does
    virtual void begin() {}    // sounds, and changes to how things look
    virtual void advance() {}  // every frame, after its clock has moved
    virtual void end() {}
    virtual std::string caption() const { return ""; }  // for the status bar; "" keeps the last one
    virtual bool movesCamera() const { return true; }   // look there when a rival does it

    // ---- how it looks
    virtual void drawBelowUnits(MapCanvas&, Batch&) const {}
    virtual void drawFrames(MapCanvas&, Batch&) const {}  // over the units, but under shells
    virtual void drawAboveUnits(MapCanvas&, Batch&) const {}
    virtual void nudge(int /*unit*/, sf::Vector2f& /*pos*/) const {}  // shifts a unit's picture while playing
    // Is this unit under way, playing or waiting to play? Then `pos` is where to draw it.
    virtual bool carries(int /*unit*/, sf::Vector2f& /*pos*/, P& /*tile*/) const { return false; }
    virtual bool isFight(int /*unit*/) const { return false; }  // does this unit fight in it?
    virtual bool isAttack() const { return false; }

    // ---- its place in the queue (AnimationPlayer looks after these)
    int seq = 0;            // numbered in order
    int batch = 0;          // non-zero: plays together with its neighbours of the same batch (a salvo)
    float delay = 0.f;      // in a batch: when this one starts, counted from the batch's start
    float t = 0.f;          // seconds since it started
    bool started = false;
    bool focus = true;      // involves the viewer: played at full length
    bool unseen = false;    // done by a stealth aircraft the viewer cannot see: show only what it hits

    int player() const { return player_; }
    P place() const { return to_; }
    bool isPlaying() const { return started && t < duration_; }
    bool isFinished() const { return t >= duration_; }

protected:
    bool isMine() const { return player_ == viewer(); }
    sf::Color teamColor() const;
    sf::Color blinkingTeamColor() const;
    float blink() const;
    std::string empire() const;
    void playMoveSound() const;

    int player_;
    int unit_;
    P from_;
    P to_;
    float duration_;
};

}  // namespace im
