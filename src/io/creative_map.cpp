#include "creative_map.hpp"
#include "scene/primitive.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <set>
#include <string>

namespace fs = std::filesystem;
namespace {
constexpr int max_world_number = 9999;
constexpr int max_tiles = 4096;
constexpr int max_objects = 16384;
constexpr int creative_type_count = base_template_count + static_cast<int>(landmarks.size());
constexpr std::u32string_view corrupt = U"地图损坏";
constexpr std::u32string_view version_error = U"地图版本不匹配";

bool finite(float value) { return std::isfinite(value); }
bool finite3(const std::array<float, 3>& value) {
  return finite(value[0]) && finite(value[1]) && finite(value[2]);
}
bool in_range(float value, float low, float high) {
  return finite(value) && value >= low && value <= high;
}
bool valid_resource(std::string_view value) {
  if (value.empty() || value.size() > 128) return false;
  return std::all_of(value.begin(), value.end(), [](unsigned char c) {
    return c > 32 && c < 127;
  });
}
bool valid_texture(std::string_view value) {
  return value.empty() ||
         std::find(object_texture_slots.begin(), object_texture_slots.end(), value) !=
             object_texture_slots.end();
}
bool parse_optional_texture(const std::string& token, std::string& texture) {
  if (token == "-") {
    texture.clear();
    return true;
  }
  if (!valid_texture(token) || token.empty()) return false;
  texture = token;
  return true;
}
int parse_world_number(std::string_view stem) {
  constexpr std::string_view prefix = "world-";
  if (stem.substr(0, prefix.size()) != prefix) return 0;
  const auto digits = stem.substr(prefix.size());
  if (digits.empty() || digits.size() > 4) return 0;
  int value = 0;
  for (char c : digits) {
    if (c < '0' || c > '9') return 0;
    value = value * 10 + (c - '0');
  }
  return value >= 1 && value <= max_world_number ? value : 0;
}

bool valid(const CreativeMapData& data) {
  if (data.number < 1 || data.number > max_world_number) return false;
  if (data.board.size() > max_tiles || data.objects.size() > max_objects) return false;
  if (!finite3(data.camera.target) ||
      !std::all_of(data.camera.target.begin(), data.camera.target.end(),
                   [](float v) { return std::abs(v) <= 100000.f; }) ||
      !finite(data.camera.azimuth) || !in_range(data.camera.distance, 3.f, 60.f))
    return false;
  if (!finite3(data.lighting.direction) ||
      !std::all_of(data.lighting.direction.begin(), data.lighting.direction.end(),
                   [](float v) { return std::abs(v) <= 10000.f; }) ||
      !finite3(data.lighting.color) ||
      !in_range(data.lighting.intensity, 0.f, 2.f) ||
      !std::all_of(data.lighting.color.begin(), data.lighting.color.end(),
                   [](float c) { return in_range(c, 0.f, 1.f); }))
    return false;
  std::set<std::pair<int, int>> coordinates;
  for (const auto& placed : data.board) {
    if (placed.coord.q < -100000 || placed.coord.q > 100000 ||
        placed.coord.r < -100000 || placed.coord.r > 100000) return false;
    if (!coordinates.insert({placed.coord.q, placed.coord.r}).second) return false;
    const auto& tile = placed.tile;
    if (tile.template_index < 0 || tile.template_index >= creative_type_count) return false;
    if (tile.rotation < 0 || tile.rotation >= 6 || tile.quest) return false;
    if (tile.is_river()) {
      // Snapping may change both outlets, but never their number.
      if (std::count(tile.edges.begin(), tile.edges.end(), 'W') != 2 ||
          std::count(tile.edges.begin(), tile.edges.end(), 'G') != 4) return false;
    } else if (tile.edges != tile_definition(tile.template_index).edges) return false;
  }
  std::set<int> ids;
  for (const auto& object : data.objects) {
    if (object.id <= 0 || !ids.insert(object.id).second) return false;
    if (int(object.kind) < 0 || int(object.kind) > 2) return false;
    if (int(object.primitive) < 0 || int(object.primitive) >= primitive_count) return false;
    if (!valid_resource(object.resource) || object.resource.rfind("landmark.", 0) == 0 ||
        object.id == std::numeric_limits<int>::max()) return false;
    if (!finite3(object.position) ||
        !std::all_of(object.position.begin(), object.position.end(),
                     [](float v) { return std::abs(v) <= 10000.f; }))
      return false;
    if (!finite(object.rotation) || !in_range(object.scale, .01f, 1000.f)) return false;
    if (!finite3(object.color) ||
        !std::all_of(object.color.begin(), object.color.end(),
                     [](float c) { return in_range(c, 0.f, 1.f); }))
      return false;
    if (!in_range(object.specular, 0.f, 1.f) || !valid_texture(object.texture)) return false;
    if (object.tile &&
        coordinates.find({object.tile->q, object.tile->r}) == coordinates.end())
      return false;
    if (object.kind == ObjectKind::Primitive) {
      PrimitiveKind parsed = PrimitiveKind::Cube;
      if (!primitive_from_resource(object.resource, parsed) || parsed != object.primitive)
        return false;
    }
  }
  return true;
}

bool read_count(std::istream& in, std::size_t& value, std::size_t limit) {
  long long raw = 0;
  if (!(in >> raw) || raw < 0 || raw > static_cast<long long>(limit)) return false;
  value = static_cast<std::size_t>(raw);
  return true;
}
}

std::u32string creative_world_name(int number) {
  std::u32string result = U"世界 ";
  std::string digits = std::to_string(std::max(0, number));
  if (digits.size() < 2) digits.insert(digits.begin(), '0');
  for (char digit : digits) result.push_back(static_cast<char32_t>(digit));
  return result;
}

std::filesystem::path creative_world_path(const std::filesystem::path& folder, int number) {
  std::string name = "world-";
  if (number < 10) name.push_back('0');
  name += std::to_string(number);
  name += ".hcw";
  return folder / name;
}

std::filesystem::path creative_thumbnail_path(const std::filesystem::path& map) {
  auto path = map;
  path += ".thumb";
  return path;
}

std::u32string_view load_deck_snapshot(const fs::path& path, DeckSnapshot& snapshot) {
  CreativeMapData data;
  const auto error = CreativeMapStore::read(path, data);
  if (!error.empty()) return error;
  const auto parsed = build_deck_snapshot(data.board);
  if (!parsed.playable() || parsed.total() != static_cast<int>(data.board.size()))
    return U"地图为空";
  for (int i = 0; i < deck_template_count; ++i)
    if (parsed.counts[i] < 0) return U"地图损坏";
  snapshot = parsed;
  return {};
}

std::vector<CreativeMapEntry> CreativeMapStore::list(const fs::path& folder, std::error_code& ec) {
  std::vector<CreativeMapEntry> entries;
  ec.clear();
  if (folder.empty() || !fs::exists(folder, ec) || ec) return entries;
  for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
    std::error_code file_ec;
    if (it->path().extension() != ".hcw" || !it->is_regular_file(file_ec)) continue;
    CreativeMapEntry entry;
    entry.path = it->path();
    entry.time = it->last_write_time(file_ec);
    if (file_ec) entry.time = {};
    CreativeMapData data;
    const auto error = read(entry.path, data);
    if (!error.empty()) {
      entry.error = error;
      entry.number = parse_world_number(entry.path.stem().string());
    } else {
      entry.number = data.number;
      entry.tiles = static_cast<int>(data.board.size());
      entry.objects = static_cast<int>(data.objects.size());
    }
    entries.push_back(std::move(entry));
  }
  if (ec) return entries;
  std::sort(entries.begin(), entries.end(), [](const auto& a, const auto& b) {
    return a.time != b.time ? a.time > b.time : a.path > b.path;
  });
  return entries;
}

int CreativeMapStore::next_number(const fs::path& folder, std::error_code& ec) {
  ec.clear();
  std::set<int> used;
  for (const auto& entry : list(folder, ec)) {
    if (entry.number > 0) used.insert(entry.number);
    const int from_name = parse_world_number(entry.path.stem().string());
    if (from_name > 0) used.insert(from_name);
  }
  if (ec) return 0;
  for (int number = 1; number <= max_world_number; ++number) {
    if (used.count(number)) continue;
    std::error_code exists_ec;
    if (fs::exists(creative_world_path(folder, number), exists_ec)) continue;
    if (exists_ec) {
      ec = exists_ec;
      return 0;
    }
    return number;
  }
  return 0;
}

bool CreativeMapStore::write(const fs::path& path, const CreativeMapData& data) {
  if (path.empty() || !valid(data)) return false;
  std::error_code ec;
  if (!path.parent_path().empty()) fs::create_directories(path.parent_path(), ec);
  if (ec) return false;
  auto temp = path;
  temp += ".tmp";
  std::ofstream out(temp);
  if (!out) return false;
  out << "HEX-CREATIVE-1 " << creative_map_version << ' ' << data.number << '\n'
      << std::setprecision(std::numeric_limits<float>::max_digits10)
      << data.camera.target[0] << ' ' << data.camera.target[1] << ' '
      << data.camera.target[2] << ' ' << data.camera.azimuth << ' '
      << data.camera.distance << '\n'
      << data.lighting.direction[0] << ' ' << data.lighting.direction[1] << ' '
      << data.lighting.direction[2] << ' ' << data.lighting.color[0] << ' '
      << data.lighting.color[1] << ' ' << data.lighting.color[2] << ' '
      << data.lighting.intensity << '\n'
      << data.board.size() << ' ' << data.objects.size() << '\n';
  for (const auto& placed : data.board) {
    const auto& tile = placed.tile;
    out << placed.coord.q << ' ' << placed.coord.r << ' ' << tile.template_index << ' '
        << tile.rotation << ' ' << std::string(tile.edges.begin(), tile.edges.end()) << '\n';
  }
  for (const auto& object : data.objects) {
    out << object.id << ' ' << int(object.kind) << ' ' << int(object.primitive) << ' '
        << object.resource << ' ' << object.position[0] << ' ' << object.position[1] << ' '
        << object.position[2] << ' ' << object.rotation << ' ' << object.scale << ' '
        << object.color[0] << ' ' << object.color[1] << ' ' << object.color[2] << ' '
        << object.specular << ' ' << (object.texture.empty() ? "-" : object.texture) << ' '
        << int(bool(object.tile)) << ' ';
    if (object.tile) out << object.tile->q << ' ' << object.tile->r << ' ';
    out << int(object.user_added) << ' ' << int(object.edited) << '\n';
  }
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

std::u32string_view CreativeMapStore::read(const fs::path& path, CreativeMapData& data) {
  std::ifstream in(path);
  if (!in) return corrupt;
  std::string tag;
  int version = 0;
  if (!(in >> tag >> version)) return corrupt;
  if (tag.rfind("HEX-CREATIVE-", 0) == 0) {
    if (tag != "HEX-CREATIVE-1" || version != creative_map_version) return version_error;
  } else return corrupt;
  CreativeMapData parsed;
  if (!(in >> parsed.number) || parsed.number < 1 || parsed.number > max_world_number)
    return corrupt;
  if (!(in >> parsed.camera.target[0] >> parsed.camera.target[1] >> parsed.camera.target[2]
        >> parsed.camera.azimuth >> parsed.camera.distance) ||
      !finite3(parsed.camera.target) || !finite(parsed.camera.azimuth) ||
      !in_range(parsed.camera.distance, 3.f, 60.f))
    return corrupt;
  if (!(in >> parsed.lighting.direction[0] >> parsed.lighting.direction[1] >>
        parsed.lighting.direction[2] >> parsed.lighting.color[0] >>
        parsed.lighting.color[1] >> parsed.lighting.color[2] >>
        parsed.lighting.intensity) ||
      !finite3(parsed.lighting.direction) || !finite3(parsed.lighting.color) ||
      !in_range(parsed.lighting.intensity, 0.f, 2.f) ||
      !std::all_of(parsed.lighting.color.begin(), parsed.lighting.color.end(),
                   [](float c) { return in_range(c, 0.f, 1.f); }))
    return corrupt;
  std::size_t tile_count = 0, object_count = 0;
  if (!read_count(in, tile_count, max_tiles) || !read_count(in, object_count, max_objects))
    return corrupt;
  parsed.board.reserve(tile_count);
  std::set<std::pair<int, int>> coordinates;
  for (std::size_t i = 0; i < tile_count; ++i) {
    PlacedTile placed;
    std::string edges;
    if (!(in >> placed.coord.q >> placed.coord.r >> placed.tile.template_index >>
          placed.tile.rotation >> edges) ||
        placed.coord.q < -100000 || placed.coord.q > 100000 ||
        placed.coord.r < -100000 || placed.coord.r > 100000 ||
        placed.tile.template_index < 0 || placed.tile.template_index >= creative_type_count ||
        placed.tile.rotation < 0 || placed.tile.rotation >= 6 || edges.size() != 6)
      return corrupt;
    if (!coordinates.insert({placed.coord.q, placed.coord.r}).second) return corrupt;
    for (std::size_t edge = 0; edge < 6; ++edge) {
      const char terrain = edges[edge];
      if (std::string_view("GFWV").find(terrain) == std::string_view::npos) return corrupt;
      placed.tile.edges[edge] = terrain;
    }
    parsed.board.push_back(placed);
  }
  parsed.objects.reserve(object_count);
  std::set<int> ids;
  for (std::size_t i = 0; i < object_count; ++i) {
    SceneObject object;
    int kind = 0, primitive = 0, bound = 0, user_added = 0, edited = 0;
    std::string texture;
    if (!(in >> object.id >> kind >> primitive >> object.resource >>
          object.position[0] >> object.position[1] >> object.position[2] >>
          object.rotation >> object.scale >> object.color[0] >> object.color[1] >>
          object.color[2] >> object.specular >> texture >> bound) ||
        object.id <= 0 || kind < 0 || kind > 2 || primitive < 0 ||
        primitive >= primitive_count || !valid_resource(object.resource) ||
        !finite3(object.position) ||
        !std::all_of(object.position.begin(), object.position.end(),
                     [](float v) { return std::abs(v) <= 10000.f; }) ||
        !finite(object.rotation) || !in_range(object.scale, .01f, 1000.f) ||
        !finite3(object.color) ||
        !std::all_of(object.color.begin(), object.color.end(),
                     [](float c) { return in_range(c, 0.f, 1.f); }) ||
        !in_range(object.specular, 0.f, 1.f) || !parse_optional_texture(texture, object.texture) ||
        !ids.insert(object.id).second)
      return corrupt;
    if (kind < 0 || kind > 2 || primitive < 0 || primitive >= primitive_count) return corrupt;
    object.kind = static_cast<ObjectKind>(kind);
    object.primitive = static_cast<PrimitiveKind>(primitive);
    if (object.kind == ObjectKind::Primitive) {
      PrimitiveKind parsed_primitive = PrimitiveKind::Cube;
      if (!primitive_from_resource(object.resource, parsed_primitive) ||
          parsed_primitive != object.primitive)
        return corrupt;
    }
    if (bound == 1) {
      HexCoord coord;
      if (!(in >> coord.q >> coord.r)) return corrupt;
      if (coordinates.find({coord.q, coord.r}) == coordinates.end()) return corrupt;
      object.tile = coord;
    } else if (bound != 0) return corrupt;
    if (!(in >> user_added >> edited) ||
        (user_added != 0 && user_added != 1) || (edited != 0 && edited != 1))
      return corrupt;
    object.user_added = user_added == 1;
    object.edited = edited == 1;
    parsed.objects.push_back(std::move(object));
  }
  if (!(in >> std::ws).eof()) return corrupt;
  if (!valid(parsed)) return corrupt;
  data = std::move(parsed);
  return {};
}

bool CreativeMapStore::write_thumbnail(const fs::path& path, int width, int height,
                                       const unsigned char* rgba) {
  if (path.empty() || !rgba || width <= 0 || height <= 0 || width > 512 || height > 512)
    return false;
  std::error_code ec;
  if (!path.parent_path().empty()) fs::create_directories(path.parent_path(), ec);
  if (ec) return false;
  auto temp = path;
  temp += ".tmp";
  std::ofstream out(temp, std::ios::binary);
  if (!out) return false;
  out << "HXTH1 " << width << ' ' << height << '\n';
  const std::size_t bytes = static_cast<std::size_t>(width) * height * 4;
  out.write(reinterpret_cast<const char*>(rgba), static_cast<std::streamsize>(bytes));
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

bool CreativeMapStore::read_thumbnail(const fs::path& path, CreativeThumbnail& thumbnail) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  std::string tag;
  int width = 0, height = 0;
  if (!(in >> tag >> width >> height) || tag != "HXTH1" || width <= 0 || height <= 0 ||
      width > 512 || height > 512 || in.get() != '\n')
    return false;
  const std::size_t bytes = static_cast<std::size_t>(width) * height * 4;
  CreativeThumbnail parsed;
  parsed.width = width;
  parsed.height = height;
  parsed.rgba.resize(bytes);
  in.read(reinterpret_cast<char*>(parsed.rgba.data()), static_cast<std::streamsize>(bytes));
  if (!in || in.gcount() != static_cast<std::streamsize>(bytes)) return false;
  thumbnail = std::move(parsed);
  return true;
}
