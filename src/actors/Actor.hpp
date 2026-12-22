#pragma once
// Actor: anything that stands on the map and belongs to someone. Units and cities are actors.

#include <string>

#include "core/Constants.hpp"
#include "core/Geometry.hpp"

namespace im {

class Actor {
public:
    virtual ~Actor();

    // A number that names this actor for the whole game (unit ids and city ids are separate series).
    int id() const { return id_; }

    // The player who owns it, or kNeutral.
    int owner() const { return owner_; }
    void setOwner(int player) { owner_ = player; }
    bool isOwnedBy(int player) const { return owner_ == player; }
    bool isNeutral() const { return owner_ == kNeutral; }

    // Where it stands.
    P pos() const { return pos_; }
    void setPos(P p) { pos_ = p; }

    // What the player sees it called: "Light Tank", "Kestwick".
    virtual std::string name() const = 0;

protected:
    Actor() = default;
    Actor(int id, int owner, P pos) : id_(id), owner_(owner), pos_(pos) {}
    Actor(const Actor&) = default;
    Actor& operator=(const Actor&) = default;
    Actor(Actor&&) = default;
    Actor& operator=(Actor&&) = default;

private:
    int id_ = 0;
    int owner_ = kNeutral;
    P pos_ = kNoPos;
};

}  // namespace im
