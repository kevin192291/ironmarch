#pragma once
// Saving and loading games. The format is text, one value per field (see Save.cpp for the version history).

#include <string>

#include "game/Game.hpp"

namespace im {

std::string saveToString(const Game& g);
bool loadFromString(Game& g, const std::string& data, std::string* error = nullptr);

bool saveToFile(const Game& g, const std::string& path);
bool loadFromFile(Game& g, const std::string& path, std::string* error = nullptr);

}  // namespace im
