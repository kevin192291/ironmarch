#include "game/Player.hpp"

#include "core/Constants.hpp"

namespace im {

namespace {

const char* kEmpireNames[kMaxPlayers] = {"Azure Concord", "Crimson Dominion", "Gilded League",  "Violet Throne",
                                         "Ember Union",   "Tidewater Pact",   "Ivory Republic", "Rose Covenant"};

}  // namespace

const char* empireName(int color) { return kEmpireNames[((color % kMaxPlayers) + kMaxPlayers) % kMaxPlayers]; }

std::string Player::adjective() const {
    const auto sp = empire.find(' ');
    return sp == std::string::npos ? empire : empire.substr(0, sp);
}

}  // namespace im
