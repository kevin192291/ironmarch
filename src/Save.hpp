#pragma once

#include <string>

#include "Game.hpp"

namespace im {

std::string saveToString(const Game& g);
bool loadFromString(Game& g, const std::string& data, std::string* error = nullptr);

bool saveToFile(const Game& g, const std::string& path);
bool loadFromFile(Game& g, const std::string& path, std::string* error = nullptr);

}  // namespace im
