#pragma once

#include <filesystem>

// Writes an 8-bit RGBA PNG (top-down rows). The file is replaced atomically.
bool write_png(const std::filesystem::path& path, int width, int height,
               const unsigned char* rgba);
std::filesystem::path next_screenshot_path(const std::filesystem::path& folder);
