#include "image_png.hpp"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {
std::uint32_t crc32(const unsigned char* data, std::size_t size) {
  std::uint32_t crc = 0xffffffffu;
  for (std::size_t i = 0; i < size; ++i) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; ++bit)
      crc = (crc >> 1) ^ (crc & 1u ? 0xedb88320u : 0u);
  }
  return crc ^ 0xffffffffu;
}

std::uint32_t adler32(const unsigned char* data, std::size_t size) {
  std::uint32_t a = 1, b = 0;
  for (std::size_t i = 0; i < size; ++i) {
    a = (a + data[i]) % 65521u;
    b = (b + a) % 65521u;
  }
  return (b << 16) | a;
}

void put_u32(std::vector<unsigned char>& out, std::uint32_t value) {
  out.push_back(static_cast<unsigned char>(value >> 24));
  out.push_back(static_cast<unsigned char>(value >> 16));
  out.push_back(static_cast<unsigned char>(value >> 8));
  out.push_back(static_cast<unsigned char>(value));
}

void put_chunk(std::vector<unsigned char>& png, const char type[5],
               const unsigned char* data, std::size_t size) {
  put_u32(png, static_cast<std::uint32_t>(size));
  const std::size_t start = png.size();
  for (int i = 0; i < 4; ++i) png.push_back(static_cast<unsigned char>(type[i]));
  if (size) png.insert(png.end(), data, data + size);
  put_u32(png, crc32(png.data() + start, 4 + size));
}

std::vector<unsigned char> encode_png(int width, int height, const unsigned char* rgba) {
  const std::size_t stride = static_cast<std::size_t>(width) * 4;
  std::vector<unsigned char> raw;
  raw.reserve((stride + 1) * static_cast<std::size_t>(height));
  for (int y = 0; y < height; ++y) {
    raw.push_back(0);
    const auto* row = rgba + stride * static_cast<std::size_t>(y);
    raw.insert(raw.end(), row, row + stride);
  }

  // zlib stream with stored deflate blocks keeps the writer dependency-free.
  std::vector<unsigned char> zlib;
  zlib.push_back(0x78);
  zlib.push_back(0x01);
  for (std::size_t offset = 0; offset < raw.size();) {
    const std::size_t chunk = std::min<std::size_t>(65535, raw.size() - offset);
    const bool last = offset + chunk == raw.size();
    zlib.push_back(last ? 1 : 0);
    zlib.push_back(static_cast<unsigned char>(chunk));
    zlib.push_back(static_cast<unsigned char>(chunk >> 8));
    const std::uint16_t inverse = static_cast<std::uint16_t>(~chunk);
    zlib.push_back(static_cast<unsigned char>(inverse));
    zlib.push_back(static_cast<unsigned char>(inverse >> 8));
    zlib.insert(zlib.end(), raw.begin() + offset, raw.begin() + offset + chunk);
    offset += chunk;
  }
  put_u32(zlib, adler32(raw.data(), raw.size()));

  std::vector<unsigned char> png{0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
  std::vector<unsigned char> ihdr;
  put_u32(ihdr, static_cast<std::uint32_t>(width));
  put_u32(ihdr, static_cast<std::uint32_t>(height));
  ihdr.insert(ihdr.end(), {8, 6, 0, 0, 0});
  put_chunk(png, "IHDR", ihdr.data(), ihdr.size());
  put_chunk(png, "IDAT", zlib.data(), zlib.size());
  put_chunk(png, "IEND", nullptr, 0);
  return png;
}

int numbered_suffix(const std::string& stem, const std::string& prefix,
                    const std::string& extension) {
  if (stem.size() <= prefix.size() + extension.size()) return 0;
  if (stem.compare(0, prefix.size(), prefix) != 0) return 0;
  if (stem.compare(stem.size() - extension.size(), extension.size(), extension) != 0) return 0;
  const auto digits = stem.substr(prefix.size(),
                                  stem.size() - prefix.size() - extension.size());
  if (digits.empty() || digits.size() > 6) return 0;
  for (char c : digits)
    if (c < '0' || c > '9') return 0;
  return std::stoi(digits);
}
}

bool write_png(const fs::path& path, int width, int height, const unsigned char* rgba) {
  if (path.empty() || !rgba || width <= 0 || height <= 0 || width > 16384 || height > 16384)
    return false;
  const auto row_bytes = static_cast<std::size_t>(width) * 4;
  if (row_bytes / 4 != static_cast<std::size_t>(width)) return false;
  std::error_code ec;
  if (!path.parent_path().empty()) fs::create_directories(path.parent_path(), ec);
  if (ec) return false;
  const auto png = encode_png(width, height, rgba);
  auto temp = path;
  temp += ".tmp";
  std::ofstream out(temp, std::ios::binary | std::ios::trunc);
  if (!out) return false;
  out.write(reinterpret_cast<const char*>(png.data()),
            static_cast<std::streamsize>(png.size()));
  out.close();
  if (!out) {
    std::error_code ignore;
    fs::remove(temp, ignore);
    return false;
  }
  fs::rename(temp, path, ec);
  if (ec) {
    std::error_code ignore;
    fs::remove(temp, ignore);
    return false;
  }
  return true;
}

fs::path next_screenshot_path(const fs::path& folder) {
  int next = 1;
  std::error_code ec;
  if (fs::is_directory(folder, ec)) {
    for (const auto& entry : fs::directory_iterator(folder, ec)) {
      if (!entry.is_regular_file(ec)) continue;
      const int number = numbered_suffix(entry.path().filename().u8string(),
                                         "screenshot-", ".png");
      if (number >= next) next = number + 1;
    }
  }
  std::ostringstream name;
  name << "screenshot-" << std::setw(2) << std::setfill('0') << next << ".png";
  return folder / name.str();
}
