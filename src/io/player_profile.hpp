#pragma once

#include "game/landmarks.hpp"
#include <filesystem>

bool load_profile(const std::filesystem::path& path, PlayerProfile& profile);
bool save_profile(const std::filesystem::path& path, const PlayerProfile& profile);
