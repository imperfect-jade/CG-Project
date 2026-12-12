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
  assert(catalog.size()==3);
  for (const auto* id : {"cozy", "orchard", "valley"}) {
    const auto pack = std::find_if(catalog.begin(), catalog.end(),
                                   [id](const auto& entry) { return entry.id == id; });
    assert(pack != catalog.end());
    assert(pack->bank_texture.filename() == "bank.png");
    for (const auto* slot : {"shore.lilies", "shore.sedge", "shore.pebbles"})
      assert(pack->models.count(slot));
    if (pack->id == "cozy") {
      assert(pack->terrain[2].texture.filename() == "water.png");
      assert(pack->terrain[2].specular == .2f);
    }
  }

  const auto layout = packs.parent_path()/"layouts"/"countryside.json";
  const auto autumn = build_decorations(layout,catalog[0],catalog[0]);
  const auto spring = build_decorations(layout,catalog[1],catalog[0]);
  const auto valley = build_decorations(layout,catalog[2],catalog[0]);
  assert(catalog[2].id=="valley" && catalog[2].models.size()==14);
  assert(!catalog[2].board_background.empty() && valley.size()==tile_templates.size()+2);
  const auto bare = read_art_pack(packs.parent_path().parent_path()/"tests"/"fixtures"/"test_placeholder");
  assert(bare.error.empty() && bare.models.empty() && bare.bank_texture.empty());
  const auto fallback = build_decorations(layout,bare,catalog[0]);
  assert(autumn.size()==tile_templates.size()+2 && spring.size()==tile_templates.size()+2);
  for (int i = 0; i < int(tile_templates.size()); ++i) {
    const auto key = decoration_pose({tile_templates[i].edges, i}).key;
    const auto& mesh = autumn.at(key);
    assert(!mesh.empty() && mesh.size()%3==0 && !spring.at(key).empty());
    assert(!valley.at(key).empty() && valley.at(key).size()%3==0);
    assert(mesh.size()==fallback.at(key).size());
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
    assert(bank && !autumn.at(bank).empty() && !spring.at(bank).empty());
    contact.edges[edge] = 1;
    assert(!shoreline_layout(lake,contact,edge));
    contact.lake_mouths[edge] = true;
    const auto* mouth = shoreline_layout(lake,contact,edge);
    assert(mouth && std::string(mouth)!=bank && !valley.at(mouth).empty());
    assert(!shoreline_layout(river_tile,contact,edge));
    assert(fallback.at(mouth).size()==autumn.at(mouth).size());
  }
  // A straight draw may bend around any corner. Reeds follow the actual water.
  for (int a = 0; a < 6; ++a) {
    for (int b = a+1; b < 6; ++b) {
      Tile river{tile_templates[0].edges, 18, 1};
      river.edges[a] = river.edges[b] = 'W';
      const auto pose = decoration_pose(river);
      assert(autumn.count(pose.key) && spring.count(pose.key));
      for (int d = 0; d < 6; ++d)
        assert((pose.key[(d+pose.rotation)%6] == 'R') == (river.edge(d) == 'W'));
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
