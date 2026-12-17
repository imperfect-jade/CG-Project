#include "assets/art_pack.hpp"
#include "scene/decoration.hpp"
#include "game/tile_templates.hpp"
#include "io/obj_model.hpp"
#include <cmath>
#include <cassert>
#include <fstream>

// Project a prop onto one material of the actual tile surface.
static bool covers(const TerrainMesh& surface, int group, float x, float z) {
  const auto& indices = surface.indices[group];
  for (size_t i=0; i<indices.size(); i+=3) {
    bool inside = true;
    for (int j=0; j<3; ++j) {
      const auto* a = surface.vertices[indices[i+j]].position;
      const auto* b = surface.vertices[indices[i+(j+1)%3]].position;
      if ((b[2]-a[2])*(x-a[0])-(b[0]-a[0])*(z-a[2]) < -1e-7f) inside = false;
    }
    if (inside) return true;
  }
  return false;
}

static void check_banks(const Tile& river, const DecorationPose& pose, const DecorationMeshes& set,
                        size_t mill, size_t wheel) {
  const auto& vertices = set.tiles.at(pose.key);
  assert(vertices.size() >= mill+wheel);
  const float angle = -pose.rotation*3.14159265f/3;
  for (int mask=0; mask<4; ++mask) {
    PlacementScore contacts;
    int outlet = 0;
    for (int i=0; i<6; ++i)
      if (river.edge(i)=='W') contacts.lake_mouths[i] = (mask & (1<<outlet++)) != 0;
    const auto surface = make_textured_tile(river,1,.28f,contacts);
    int dry = 0, wet = 0;
    for (size_t i=0; i<mill+wheel; ++i) {
      const auto* p = vertices[i].position;
      const float x = p[0]*std::cos(angle)-p[2]*std::sin(angle);
      const float z = p[0]*std::sin(angle)+p[2]*std::cos(angle);
      if (i<mill && p[1]<=.14f) {
        assert(covers(surface,0,x,z));
        ++dry;
      }
      if (i>=mill && p[1]<.14f) {
        assert(covers(surface,2,x,z));
        ++wet;
      }
    }
    assert(dry && wet);
  }
}

static void check_decoration_bounds() {
  TerrainVertex a{}, b{};
  a.position[0]=.3f;
  a.position[1]=-.2f;
  a.position[2]=.4f;
  b.position[1]=1.6f;
  const auto bounds=decoration_bounds({a,b});
  assert(std::abs(bounds.radius-.5f)<1e-6f);
  std::array<float,16> clip={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
  for (float sign : {-1.f,1.f}) {
    assert(bounds.intersects(clip,sign*1.5f,0));
    assert(!bounds.intersects(clip,sign*1.51f,0));
    assert(bounds.intersects(clip,0,sign*1.5f));
    assert(!bounds.intersects(clip,0,sign*1.51f));
  }
  clip[13]=-2.5f;
  assert(bounds.intersects(clip,0,0)); // Only the roof is visible.
  clip[13]=-2.7f;
  assert(!bounds.intersects(clip,0,0));
  clip[13]=1.1f;
  assert(bounds.intersects(clip,0,0));
  clip[13]=1.3f;
  assert(!bounds.intersects(clip,0,0));
  clip[13]=0;
  clip[15]=-1;
  assert(!bounds.intersects(clip,0,0));
}

int main(int argc, char** argv) {
  check_decoration_bounds();
  assert(decoration_lod(360)==0 && decoration_lod(359)==1);
  assert(decoration_lod(240)==1 && decoration_lod(239)==2);
  assert(decoration_lod(130)==2 && decoration_lod(129)==3);
  assert(decoration_lod(325,0)==0 && decoration_lod(323,0)==1);
  assert(decoration_lod(395,1)==1 && decoration_lod(397,1)==0);
  assert(decoration_lod(217,1)==1 && decoration_lod(215,1)==2);
  assert(decoration_lod(263,2)==2 && decoration_lod(265,2)==1);
  assert(decoration_lod(118,2)==2 && decoration_lod(116,2)==3);
  assert(decoration_lod(142,3)==3 && decoration_lod(144,3)==2);
  assert(decoration_lod(500,3)==0 && decoration_lod(50,0)==3);
  assert(argc == 2);
  namespace fs = std::filesystem;
  const fs::path packs = fs::u8path(argv[1]);
  const auto catalog = discover_art_packs(packs);
  assert(catalog.size()==3);
  assert(catalog.front().id=="valley");
  assert(catalog[1].id=="cozy" && catalog[2].id=="orchard");
  for (const auto& pack : catalog) {
    assert(pack.error.empty() && !pack.name.empty());
    assert(pack.models.size()==(pack.id=="valley" ? 23 : 14) && !pack.board_background.empty());
    assert(pack.bank_texture.filename() == "bank.png");
    for (const auto* slot : {"shore.lilies", "shore.sedge", "shore.pebbles"})
      assert(pack.models.count(slot));
    assert(pack.terrain[2].texture.filename() == "water.png");
  }
  assert(catalog[1].terrain[2].specular == .2f);

  const auto layout = packs.parent_path()/"layouts"/"countryside.json";
  const auto& defaults = catalog.front();
  const auto valley = build_decorations(layout,defaults,defaults);
  std::map<std::string,std::size_t> previous;
  for (const auto& [key,mesh] : valley.tiles) previous[key]=mesh.size();
  for (int level=1;level<=3;++level) {
    for (const auto& [slot,path] : defaults.models) {
      const auto folder=path.parent_path()/("lod"+std::to_string(level));
      const auto mesh=read_obj_model(folder/path.filename(),defaults.directory);
      assert(!mesh.empty() && mesh.size()%3==0);
    }
    const auto simplified=build_decorations(layout,defaults,defaults,level);
    assert(simplified.tiles.size()==valley.tiles.size());
    assert(simplified.village.empty() && simplified.duck.empty());
    for (const auto& [key,mesh] : simplified.tiles) {
      assert(!mesh.empty() && mesh.size()<previous.at(key));
      previous[key]=mesh.size();
    }
  }
  const auto autumn = build_decorations(layout,catalog[1],defaults);
  const auto spring = build_decorations(layout,catalog[2],defaults);
  const auto mill = read_obj_model(defaults.models.at("landmark.watermill"),defaults.directory);
  const auto wheel = read_obj_model(defaults.models.at("landmark.waterwheel"),defaults.directory);
  assert(!mill.empty() && !wheel.empty());
  const Tile village{tile_templates[3].edges,3};
  assert(decoration_pose(village).key=="VVVVVV");
  assert(decoration_pose(village,"landmark.town_hall").key=="landmark.town_hall");
  for (const auto& item : std::map<std::string,std::string>{
         {"treehouse","FFFFFF"}, {"lighthouse","WWWWGG"}, {"castle","FFVVVG"},
         {"church","VVVVGG"}, {"camp","FFGGGG"}, {"bear_den","FFFFGG"}}) {
    const auto key = "landmark."+item.first;
    assert(defaults.models.count(key));
    Tile tile;
    for (int i=0; i<6; ++i) tile.edges[i]=item.second[i];
    for (int turn=0; turn<6; ++turn) {
      tile.rotation = turn;
      const auto pose = decoration_pose(tile,key);
      assert(pose.key==key && pose.rotation==turn && valley.tiles.count(key));
    }
  }
  const auto beacon = read_obj_model(defaults.models.at("landmark.lighthouse"),defaults.directory);
  const auto& tower = valley.tiles.at("landmark.lighthouse");
  assert(!beacon.empty() && tower.size()>=beacon.size());
  // Keep the stone sill dry with any combination of lake or river neighbours.
  const Tile headland{tile_templates[13].edges,13};
  for (int mask=0; mask<16; ++mask) {
    PlacementScore contacts;
    for (int i=0; i<4; ++i) {
      contacts.edges[i]=1;
      contacts.lake_mouths[i]=(mask & (1<<i))!=0;
    }
    const auto surface = make_textured_tile(headland,1,.28f,contacts);
    int base = 0;
    for (size_t i=0; i<beacon.size(); ++i) {
      const auto* p = tower[i].position;
      if (p[1]==.14f) {
        assert(covers(surface,0,p[0],p[2]));
        ++base;
      }
    }
    assert(base);
  }
  const auto bare = read_art_pack(packs.parent_path().parent_path()/"tests"/"fixtures"/"test_placeholder");
  assert(bare.error.empty() && bare.models.empty() && bare.bank_texture.empty());
  const auto fallback = build_decorations(layout,bare,defaults);
  for (const auto* set : {&valley,&autumn,&spring,&fallback}) {
    assert(set->tiles.size()==tile_templates.size()+2+10);
    for (const auto* key : {"landmark.town_hall", "landmark.treehouse", "landmark.lighthouse",
                            "landmark.castle", "landmark.church", "landmark.camp",
                            "landmark.bear_den", "landmark.watermill.GGRGGR",
                            "landmark.watermill.GGRGRG", "landmark.watermill.GGRRGG"}) {
      const auto& mesh = set->tiles.at(key);
      if (set==&fallback) assert(mesh.size()==valley.tiles.at(key).size());
      assert(!mesh.empty() && mesh.size()%3==0);
      for (const auto& v : mesh) {
        const auto* p = v.position;
        assert(std::isfinite(p[1]) && p[0]*p[0]+p[2]*p[2]<1);
        const auto* n = v.normal;
        assert(std::fabs(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]-1)<.001f);
      }
    }
    assert(!set->village.empty() && !set->duck.empty());
    assert(set->village.size()%3==0 && set->duck.size()%3==0);
  }
  assert(valley.village.size()==fallback.village.size());
  assert(valley.duck.size()==fallback.duck.size());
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
      const auto landmark = decoration_pose(river,"landmark.watermill");
      assert(landmark.key=="landmark.watermill."+pose.key && landmark.rotation==pose.rotation);
      check_banks(river,landmark,valley,mill.size(),wheel.size());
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
