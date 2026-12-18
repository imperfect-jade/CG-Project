#include "io/creative_map.hpp"
#include "app/creative.hpp"

#include <cassert>
#include <chrono>
#include <cmath>
#include <fstream>

namespace fs = std::filesystem;

namespace {
CreativeMapData sample_map(int number) {
  CreativeMapData map;
  map.number = number;
  PlacedTile tile;
  tile.coord = {0, 0};
  tile.tile = Tile{tile_definition(0).edges, 0, 0};
  map.board.push_back(tile);
  PlacedTile other;
  other.coord = {1, 0};
  other.tile = Tile{tile_definition(base_template_count + 0).edges,
                    base_template_count + 0, 2};
  map.board.push_back(other);

  SceneObject decoration;
  decoration.id = 4;
  decoration.kind = ObjectKind::Model;
  decoration.resource = "tree.broadleaf";
  decoration.position = {.25f, .14f, -.30f};
  decoration.rotation = -.5f;
  decoration.scale = 1.2f;
  decoration.color = {.9f, .8f, .7f};
  decoration.specular = .35f;
  decoration.texture = "F";
  decoration.tile = HexCoord{0, 0};
  decoration.user_added = true;
  decoration.edited = true;
  map.objects.push_back(decoration);

  SceneObject primitive;
  primitive.id = 9;
  primitive.kind = ObjectKind::Primitive;
  primitive.primitive = PrimitiveKind::HexPrism;
  primitive.resource = "primitive.hex_prism";
  primitive.position = {2.f, .2f, -1.f};
  primitive.rotation = 1.1f;
  primitive.scale = .75f;
  primitive.color = {.2f, .4f, .9f};
  map.objects.push_back(primitive);

  map.lighting.direction = {-.2f, .8f, .4f};
  map.lighting.color = {.8f, .9f, 1.f};
  map.lighting.intensity = 1.3f;
  map.camera.target = {1.2f, 0.f, -.6f};
  map.camera.azimuth = .7f;
  map.camera.distance = 12.5f;
  return map;
}

bool same(float a, float b) { return std::fabs(a - b) < 1.e-4f; }
}

int main() {
  const auto folder = fs::temp_directory_path() / ("hexhaven-map-test-" + std::to_string(
      std::chrono::steady_clock::now().time_since_epoch().count()));
  fs::create_directory(folder);
  assert(creative_world_name(1) == U"世界 01");
  assert(creative_world_name(10) == U"世界 10");
  assert(creative_world_path(folder, 2) == folder / "world-02.hcw");

  const auto path = creative_world_path(folder, 1);
  const auto map = sample_map(1);
  assert(CreativeMapStore::write(path, map));
  CreativeMapData loaded;
  assert(CreativeMapStore::read(path, loaded).empty());
  assert(loaded.number == 1 && loaded.board.size() == 2 && loaded.objects.size() == 2);
  assert(loaded.board[0].coord == (HexCoord{0, 0}) &&
         loaded.board[1].tile.template_index == base_template_count);
  assert(loaded.board[1].tile.edges == tile_definition(base_template_count).edges);
  assert(loaded.objects[0].id == 4 && loaded.objects[0].kind == ObjectKind::Model);
  assert(loaded.objects[0].resource == "tree.broadleaf");
  assert(loaded.objects[0].tile && *loaded.objects[0].tile == (HexCoord{0, 0}));
  assert(same(loaded.objects[0].position[0], .25f) &&
         same(loaded.objects[0].rotation, -.5f) &&
         same(loaded.objects[0].scale, 1.2f) &&
         same(loaded.objects[0].specular, .35f));
  assert(loaded.objects[0].texture == "F" &&
         loaded.objects[0].user_added && loaded.objects[0].edited);
  assert(loaded.objects[1].id == 9 && loaded.objects[1].primitive == PrimitiveKind::HexPrism);
  assert(!loaded.objects[1].tile && loaded.objects[1].texture.empty());
  assert(same(loaded.lighting.direction[0], -.2f) &&
         same(loaded.lighting.color[1], .9f) &&
         same(loaded.lighting.intensity, 1.3f));
  assert(same(loaded.camera.target[0], 1.2f) &&
         same(loaded.camera.target[2], -.6f) &&
         same(loaded.camera.azimuth, .7f) &&
         same(loaded.camera.distance, 12.5f));

  // Retired controls must not strip legacy models, materials or lighting on re-save.
  Creative editor;
  editor.start({});
  editor.restore(loaded);
  editor.cursor = {3, 0};
  assert(editor.place());
  editor.undo();
  const auto copy = folder / "resaved.hcw";
  assert(CreativeMapStore::write(copy, editor.snapshot(loaded.number, loaded.camera)));
  auto contents = [](const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
  };
  assert(contents(copy) == contents(path));
  fs::remove(copy);

  // The second map is independent, numbered automatically, and sortable in a listing.
  const auto second_path = creative_world_path(folder, 2);
  assert(CreativeMapStore::write(second_path, sample_map(2)));
  std::error_code ec;
  const int next = CreativeMapStore::next_number(folder, ec);
  assert(!ec && next == 3);
  assert(CreativeMapStore::list(folder, ec).size() == 2 && !ec);

  // A damaged map is reported without modifying the data already in memory.
  CreativeMapData untouched = loaded;
  const auto corrupt = folder / "world-09.hcw";
  std::ofstream(corrupt) << "HEX-CREATIVE-1 1 9 broken\n";
  assert(CreativeMapStore::read(corrupt, loaded) == U"地图损坏");
  assert(loaded.number == untouched.number && loaded.board.size() == untouched.board.size());
  // Valid terrain letters alone do not guarantee a renderable tile.
  for (const char* tile : {"18 0 WWWGGG", "18 0 WGGGGG", "0 0 WWWWWW"}) {
    std::ofstream(corrupt) << "HEX-CREATIVE-1 1 9\n0 0 0 0 10\n0 1 0 1 1 1 1\n1 0\n0 0 "
                           << tile << '\n';
    assert(!CreativeMapStore::read(corrupt, loaded).empty());
  }
  auto split = sample_map(1);
  split.objects.front().resource = "landmark.waterwheel";
  assert(!CreativeMapStore::write(path, split));
  const auto entries = CreativeMapStore::list(folder, ec);
  assert(entries.size() == 3 && !ec);
  int damaged = 0;
  for (const auto& entry : entries)
    if (entry.path == corrupt) {
      assert(!entry.error.empty());
      assert(entry.number == 9 && entry.tiles == 0);
      ++damaged;
    }
  assert(damaged == 1);
  const auto version_path = folder / "world-08.hcw";
  std::ofstream(version_path) << "HEX-CREATIVE-2 2 8\n";
  assert(CreativeMapStore::read(version_path, loaded) == U"地图版本不匹配");

  // Invalid data and a failed temporary write leave the last valid file intact.
  auto invalid = sample_map(1);
  invalid.board.push_back(invalid.board.front());
  assert(!CreativeMapStore::write(path, invalid));
  CreativeMapData still;
  assert(CreativeMapStore::read(path, still).empty() && still.board.size() == 2);
  auto blocked = path;
  blocked += ".tmp";
  fs::create_directory(blocked);
  auto changed = sample_map(1);
  changed.lighting.intensity = .7f;
  assert(!CreativeMapStore::write(path, changed));
  assert(CreativeMapStore::read(path, still).empty() &&
         same(still.lighting.intensity, 1.3f));
  // A saved map converts into a fixed Normal deck; only template identities survive.
  DeckSnapshot deck;
  assert(load_deck_snapshot(path, deck).empty());
  assert(deck.playable() && deck.total() == 2);
  assert(deck.counts[0] == 1 && deck.counts[base_template_count] == 1);
  const auto empty_path = folder / "empty.hcw";
  CreativeMapData empty = sample_map(7);
  empty.board.clear();
  empty.objects.clear();
  assert(CreativeMapStore::write(empty_path, empty));
  DeckSnapshot untouched_deck = deck;
  assert(load_deck_snapshot(empty_path, deck) == U"地图为空");
  assert(deck == untouched_deck);
  assert(!load_deck_snapshot(corrupt, deck).empty());
  assert(deck == untouched_deck);
  fs::remove(blocked);

  // Thumbnails round-trip and reject invalid dimensions or headers.
  const auto thumb_path = creative_thumbnail_path(path);
  const unsigned char pixels[] = {1, 2, 3, 255, 4, 5, 6, 255,
                                  7, 8, 9, 255, 10, 11, 12, 255};
  assert(CreativeMapStore::write_thumbnail(thumb_path, 2, 2, pixels));
  CreativeThumbnail thumb;
  assert(CreativeMapStore::read_thumbnail(thumb_path, thumb));
  assert(thumb.width == 2 && thumb.height == 2 && thumb.rgba.size() == 16);
  for (int i = 0; i < 16; ++i) assert(thumb.rgba[i] == pixels[i]);
  assert(!CreativeMapStore::write_thumbnail(thumb_path, 0, 2, pixels));
  std::ofstream(thumb_path, std::ios::trunc) << "bad";
  assert(!CreativeMapStore::read_thumbnail(thumb_path, thumb));

  fs::remove_all(folder);
}
