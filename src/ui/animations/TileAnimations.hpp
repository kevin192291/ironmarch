#pragma once
// The short animations of a single tile: a unit blows up, a city changes hands, a unit is raised, or gets
// on or off a transport.

#include "ui/animations/Animation.hpp"

namespace im {

// A unit blows up. It has left the game already; the AnimationPlayer keeps a copy on screen until this starts.
class DestroyedAnimation final : public Animation {
public:
    DestroyedAnimation(GameScreen& screen, const GameEvent& event) : Animation(screen, event, 0.35f) {}
    void begin() override;
    std::string caption() const override;
};

// The rest frame their tile in the owner's colour.
class TileAnimation : public Animation {
public:
    using Animation::Animation;
    void drawFrames(MapCanvas& canvas, Batch& batch) const override;
};

class ClaimAnimation final : public TileAnimation {
public:
    ClaimAnimation(GameScreen& screen, const GameEvent& event) : TileAnimation(screen, event, 0.45f), city_(event.other), before_(event.a) {}
    void begin() override;
    void end() override;
    std::string caption() const override;

private:
    int city_;
    int before_;  // whose it was
};

class RecruitAnimation final : public TileAnimation {
public:
    RecruitAnimation(GameScreen& screen, const GameEvent& event) : TileAnimation(screen, event, 0.15f), city_(event.other) {}
    void begin() override;
    std::string caption() const override;
    bool movesCamera() const override { return false; }

private:
    int city_;
};

class BoardAnimation final : public TileAnimation {
public:
    BoardAnimation(GameScreen& screen, const GameEvent& event) : TileAnimation(screen, event, 0.12f) {}
    void begin() override { snd_.play(Sfx::Click, 45.f); }
};

class UnloadAnimation final : public TileAnimation {
public:
    UnloadAnimation(GameScreen& screen, const GameEvent& event) : TileAnimation(screen, event, 0.15f) {}
    void begin() override { playMoveSound(); }
};

}  // namespace im
