#include "assets/art_pack.hpp"
#include "scene/decoration.hpp"
#include "game/tile_templates.hpp"
#include <cmath>
#include <algorithm>
#include <cassert>
#include <fstream>

int main(int argc, char** argv) {
  assert(argc == 2);
  namespace fs = std::filesystem;
  const fs::path packs = fs::u8path(argv[1]);
  const auto catalog = discover_art_packs(packs);
  for (const auto& pack : catalog) assert(pack.error.empty() && !pack.name.empty());
  assert(catalog.size()==2);
  for (const auto* id : {"cozy", "orchard"}) {
    const auto pack = std::find_if(catalog.begin(), catalog.end(),
                                   [id](const auto& entry) { return entry.id == id; });
    assert(pack != catalog.end());
    if (pack->id == "cozy") {
      assert(pack->terrain[2].texture.filename() == "water.png");
      assert(pack->terrain[2].specular == .2f);
    }
  }

  const auto layout = packs.parent_path()/"layouts"/"countryside.json";
  const auto autumn = build_decorations(layout,catalog[0],catalog[0]);
  const auto spring = build_decorations(layout,catalog[1],catalog[0]);
  const auto bare = read_art_pack(packs.parent_path().parent_path()/"tests"/"fixtures"/"test_placeholder");
  assert(bare.error.empty() && bare.models.empty());
  const auto fallback = build_decorations(layout,bare,catalog[0]);
  assert(autumn.tiles.size()==tile_templates.size() && spring.tiles.size()==tile_templates.size());
  for (const auto* set : {&autumn,&spring,&fallback}) {
    assert(!set->village.empty() && !set->duck.empty());
    assert(set->village.size()%3==0 && set->duck.size()%3==0);
  }
  assert(autumn.village.size()==fallback.village.size());
  assert(autumn.duck.size()==fallback.duck.size());
  for (const TileTemplate& tile : tile_templates) {
    const auto& key = tile.edges;
    const auto& mesh = autumn.tiles.at(key);
    assert(!mesh.empty() && mesh.size()%3==0 && !spring.tiles.at(key).empty());
    assert(mesh.size()==fallback.tiles.at(key).size());
    for (const auto& v : mesh) {
      assert(std::isfinite(v.position[1]));
      const auto& n = v.normal;
      assert(std::fabs(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]-1)<.001f);
    }
  }
  auto broken = catalog[1];
  broken.models["building.cottage"] = packs/"absent.obj";
  bool rejected = false;
  try { build_decorations(layout,broken,catalog[0]); }
  catch (const std::exception&) { rejected = true; }
  assert(rejected);

  const auto fixture = fs::current_path()/"pack-manifest-fixture";
  fs::create_directories(fixture/"tile");
  std::ofstream(fixture/"tile"/"surface.png").put('x'); // Parsing only; decoding belongs to activation.
  auto manifest = [&](std::string specular, std::string texture) {
    std::string text = R"({"id":"custom","name":"Paint","format_version":1,"terrain":{)";
    for (char terrain : std::string("GFWV")) {
      if (terrain != 'G') text += ",";
      text += std::string("\"")+terrain+"\":{\"texture\":\""+texture+
              "\",\"diffuse\":[0.4,0.5,0.6],\"specular\":"+specular+"}";
    }
    std::ofstream(fixture/"manifest.json") << text << "}}";
    return read_art_pack(fixture);
  };
  auto valid = manifest("0.35","tile/surface.png");
  assert(valid.error.empty() && valid.terrain[1].diffuse[1] == .5f);
  assert(!manifest("1.1","tile/surface.png").error.empty());
  assert(!manifest("0.4","../surface.png").error.empty());
  std::ofstream(fixture/"manifest.json") << "{}";
  assert(!read_art_pack(fixture).error.empty());
  fs::remove(fixture/"manifest.json");
  fs::remove(fixture/"tile"/"surface.png");
  fs::remove(fixture/"tile");
  fs::remove(fixture);
}
