#pragma once

#include "game/landmarks.hpp"
#include <filesystem>
#include <map>
using CountedTurns = std::map<std::string,int>;

bool load_profile(const std::filesystem::path& path, PlayerProfile& profile, CountedTurns* turns=nullptr);
bool save_profile(const std::filesystem::path& path, const PlayerProfile& profile, CountedTurns* turns=nullptr);
