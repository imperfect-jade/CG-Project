#include "assets/art_pack.hpp"
#include "scene/decoration.hpp"
#include "game/tile_templates.hpp"
#include <cmath>
#include <cassert>
#include <fstream>

int main(int argc, char** argv) {
  assert(argc == 2);
  namespace fs = std::filesystem;
  const fs::path packs = fs::u8path(argv[1]);
  const auto catalog = discover_art_packs(packs);
  assert(catalog.size()==3);
  assert(catalog.front().id=="valley");
  assert(catalog[1].id=="cozy" && catalog[2].id=="orchard");
  for (const auto& pack : catalog) {
    assert(pack.error.empty() && !pack.name.empty());
    assert(pack.models.size()==14 && !pack.board_background.empty());
    assert(pack.bank_texture.filename() == "bank.png");
    for (const auto* slot : {"shore.lilies", "shore.sedge", "shore.pebbles"})
      assert(pack.models.count(slot));
    assert(pack.terrain[2].texture.filename() == "water.png");
  }
  assert(catalog[1].terrain[2].specular == .2f);

  const auto layout = packs.parent_path()/"layouts"/"countryside.json";
  const auto& defaults = catalog.front();
  const auto valley = build_decorations(layout,defaults,defaults);
  const auto autumn = build_decorations(layout,catalog[1],defaults);
  const auto spring = build_decorations(layout,catalog[2],defaults);
  assert(valley.tiles.size()==tile_templates.size()+2);
  const auto bare = read_art_pack(packs.parent_path().parent_path()/"tests"/"fixtures"/"test_placeholder");
  assert(bare.error.empty() && bare.models.empty() && bare.bank_texture.empty());
  const auto fallback = build_decorations(layout,bare,defaults);
  for (const auto* set : {&valley,&autumn,&spring,&fallback}) {
    assert(!set->village.empty() && !set->duck.empty());
    assert(set->village.size()%3==0 && set->duck.size()%3==0);
  }
  assert(valley.village.size()==fallback.village.size());
  assert(valley.duck.size()==fallback.duck.size());
  assert(autumn.tiles.size()==tile_templates.size()+2 && spring.tiles.size()==tile_templates.size()+2);
  for (int i = 0; i < int(tile_templates.size()); ++i) {
    const auto key = decoration_pose({tile_templates[i].edges, i}).key;
    const auto& mesh = valley.tiles.at(key);
    assert(!mesh.empty() && mesh.size()%3==0);
    assert(!autumn.tiles.at(key).empty() && autumn.tiles.at(key).size()%3==0 && !spring.tiles.at(key).empty());
    assert(mesh.size()==fallback.tiles.at(key).size());
    for (const auto& v : mesh) {
      assert(std::isfinite(v.position[1]));
      const auto& n = v.normal;
      assert(std::fabs(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]-1)<.001f);
    }
  }
  // Only the lake owns a connector. Matching lakes stay open all the way across.
  const Tile lake{tile_templates[2].edges,2};
  const Tile river_tile{tile_templates[18].edges,18};
  for (int edge=0; edge<6; ++edge) {
    PlacementScore contact;
    assert(!shoreline_layout(lake,contact,edge));
    contact.edges[edge] = -1;
    const auto* bank = shoreline_layout(lake,contact,edge);
    assert(bank && !valley.tiles.at(bank).empty() && !autumn.tiles.at(bank).empty() && !spring.tiles.at(bank).empty());
    contact.edges[edge] = 1;
    assert(!shoreline_layout(lake,contact,edge));
    contact.lake_mouths[edge] = true;
    const auto* mouth = shoreline_layout(lake,contact,edge);
    assert(mouth && std::string(mouth)!=bank && !valley.tiles.at(mouth).empty());
    assert(!shoreline_layout(river_tile,contact,edge));
    assert(fallback.tiles.at(mouth).size()==valley.tiles.at(mouth).size());
  }
  // A straight draw may bend around any corner. Reeds follow the actual water.
  for (int a = 0; a < 6; ++a) {
    for (int b = a+1; b < 6; ++b) {
      Tile river{tile_templates[0].edges, 18, 1};
      river.edges[a] = river.edges[b] = 'W';
      const auto pose = decoration_pose(river);
      assert(valley.tiles.count(pose.key) && autumn.tiles.count(pose.key) && spring.tiles.count(pose.key));
      for (int d = 0; d < 6; ++d)
        assert((pose.key[(d+pose.rotation)%6] == 'R') == (river.edge(d) == 'W'));
    }
  }
  auto broken = catalog[1];
  broken.models["building.cottage"] = packs/"absent.obj";
  bool rejected = false;
  try { build_decorations(layout,broken,defaults); }
  catch (const std::exception&) { rejected = true; }
  assert(rejected);

  const auto fixture = fs::current_path()/"pack-manifest-fixture";
  fs::create_directories(fixture/"tile");
  std::ofstream(fixture/"tile"/"surface.png").put('x'); // Parsing only; decoding belongs to activation.
  auto manifest = [&](std::string specular, std::string texture, std::string bank = {}) {
    std::string text = R"({"id":"custom","name":"Paint","format_version":1,"terrain":{)";
    for (char terrain : std::string("GFWV")) {
      if (terrain != 'G') text += ",";
      text += std::string("\"")+terrain+"\":{\"texture\":\""+texture+
              "\",\"diffuse\":[0.4,0.5,0.6],\"specular\":"+specular;
      if (terrain=='W' && !bank.empty()) text += ",\"bank\":\""+bank+"\"";
      text += "}";
    }
    std::ofstream(fixture/"manifest.json") << text << "}}";
    return read_art_pack(fixture);
  };
  assert(!manifest("0.4","tile/surface.png","tile/missing.png").error.empty());
  assert(!manifest("0.4","tile/surface.png","../bank.png").error.empty());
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
