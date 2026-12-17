#include "decoration.hpp"
#include "game/river.hpp"
#include "io/obj_model.hpp"
#include "picojson.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>

DecorationBounds decoration_bounds(const std::vector<TerrainVertex>& vertices) {
  DecorationBounds bounds;
  float radius_squared=0;
  for (const auto& vertex : vertices) {
    const auto& p=vertex.position;
    radius_squared=std::max(radius_squared,p[0]*p[0]+p[2]*p[2]);
    bounds.bottom=std::min(bounds.bottom,p[1]);
    bounds.top=std::max(bounds.top,p[1]);
  }
  bounds.radius=std::sqrt(radius_squared);
  return bounds;
}

bool DecorationBounds::intersects(const std::array<float,16>& mvp, float x, float z) const {
  // Clip planes are row W +/- each spatial row of the column-major matrix.
  // Reject only if even the most positive box corner lies outside one plane.
  for (int axis=0;axis<3;++axis) {
    for (float sign : {-1.f,1.f}) {
      auto coefficient=[&](int col) { return mvp[4*col+3]+sign*mvp[4*col+axis]; };
      const float a=coefficient(0), b=coefficient(1), c=coefficient(2);
      const float maximum=a*x+c*z+coefficient(3)+std::max(b*bottom,b*top)
                          +radius*(std::abs(a)+std::abs(c));
      if (maximum < -.001f) return false;
    }
  }
  return true;
}

int decoration_lod(float pixels, int previous) {
  constexpr float thresholds[]={360.f,240.f,130.f};
  if (previous<0) {
    int level=0;
    while (level<3 && pixels<thresholds[level]) ++level;
    return level;
  }
  while (previous>0 && pixels>=1.1f*thresholds[previous-1]) --previous;
  while (previous<3 && pixels<.9f*thresholds[previous]) ++previous;
  return previous;
}

DecorationPose decoration_pose(const Tile& tile, const std::string& landmark) {
  if (!tile.is_river())
    return {landmark.empty() ? std::string(tile.edges.begin(),tile.edges.end()) : landmark, tile.rotation};
  // The three bank layouts all start on the west edge, regardless of the
  // shape originally drawn. R only identifies narrow mouths in the art file.
  const auto bend = river_bend(tile);
  DecorationPose pose{"GGRGGG", (2 - bend.start + 6) % 6};
  pose.key[2 + bend.span] = 'R';
  if (!landmark.empty()) pose.key = landmark + "." + pose.key;
  return pose;
}

const char* shoreline_layout(const Tile& tile, const PlacementScore& contacts, int edge) {
  if (tile.is_river() || tile.edge(edge)!='W') return nullptr;
  if (contacts.lake_mouths[edge]) return "lake_mouth";
  return contacts.edges[edge]<0 ? "lake_bank" : nullptr;
}

namespace {
std::vector<DecorationInstance> read_instances(const picojson::value& instances) {
  if (!instances.is<picojson::array>()) throw std::runtime_error("Invalid decoration list");
  std::vector<DecorationInstance> result;
  for (const auto& prop : instances.get<picojson::array>()) {
    if (!prop.is<picojson::array>()) throw std::runtime_error("Invalid decoration instance");
    const auto size = prop.get<picojson::array>().size();
    if ((size!=5 && size!=6) || !prop.get(0).is<std::string>())
      throw std::runtime_error("Invalid decoration instance");
    for (std::size_t i=1; i<size; ++i)
      if (!prop.get(i).is<double>()) throw std::runtime_error("Invalid decoration transform");
    result.push_back({prop.get(0).get<std::string>(),
                      static_cast<float>(prop.get(1).get<double>()),
                      static_cast<float>(size==6 ? prop.get(5).get<double>() : 0.0),
                      static_cast<float>(prop.get(2).get<double>()),
                      static_cast<float>(prop.get(3).get<double>()),
                      static_cast<float>(prop.get(4).get<double>())});
  }
  return result;
}
}

DecorationLayout read_decoration_layout(const std::filesystem::path& layout) {
  std::ifstream input(layout);
  picojson::value document;
  if (!input || !picojson::parse(document,input).empty() || !document.is<picojson::object>() ||
      !document.get("templates").is<picojson::object>())
    throw std::runtime_error("Invalid countryside layout");

  DecorationLayout result;
  for (const auto& entry : document.get("templates").get<picojson::object>()) {
    if (entry.first.size()!=6) throw std::runtime_error("Invalid decoration template");
    result[entry.first] = read_instances(entry.second);
  }
  const auto& landmarks = document.get("landmarks");
  if (!landmarks.is<picojson::object>()) throw std::runtime_error("Missing landmark layouts");
  for (const auto& entry : landmarks.get<picojson::object>()) {
    if (entry.first.rfind("landmark.",0)!=0) throw std::runtime_error("Invalid landmark key");
    result[entry.first] = read_instances(entry.second);
  }
  const auto& shores = document.get("shorelines");
  if (!shores.is<picojson::object>()) throw std::runtime_error("Missing shoreline layouts");
  for (const auto* key : {"lake_mouth","lake_bank"})
    result[key] = read_instances(shores.get(key));
  return result;
}

DecorationMeshes build_decorations(const std::filesystem::path& layout, const ArtPack& pack,
                                   const ArtPack& defaults, int lod) {
  const auto parsed = read_decoration_layout(layout);

  std::map<std::string,std::vector<ModelVertex>> models;
  auto load_model = [&](const std::string& slot, const ArtPack& source) {
    const auto& original=source.models.at(slot);
    if (pack.id=="valley" && source.id=="valley") {
      for (int level=lod;level>0;--level) {
        const auto folder=original.parent_path()/("lod"+std::to_string(level));
        auto candidate=folder/original.filename();
        if (!std::filesystem::is_regular_file(candidate) ||
            !std::filesystem::is_regular_file(candidate.replace_extension(".mtl"))) continue;
        const auto path=pack_file(source.directory,folder,original.filename().u8string(),".obj");
        models.emplace(slot,read_obj_model(path,source.directory));
        return;
      }
    }
    models.emplace(slot,read_obj_model(original,source.directory));
  };
  for (const auto& entry : pack.models) load_model(entry.first,pack);
  auto place = [&](std::vector<TerrainVertex>& vertices, const std::string& slot,
                   float x, float y, float z, float scale, float yaw) {
    if (!models.count(slot)) {
      if (!defaults.models.count(slot)) throw std::runtime_error("Missing model slot: " + slot);
      load_model(slot,defaults);
    }
    const float c=std::cos(yaw), s=std::sin(yaw);
    for (const auto& v : models.at(slot)) {
      const auto& p=v.position;
      const auto& n=v.normal;
      vertices.push_back({{x+scale*(c*p[0]-s*p[2]), y+scale*p[1], z+scale*(s*p[0]+c*p[2])},
                          {}, {c*n[0]-s*n[2], n[1], s*n[0]+c*n[2]},
                          {v.color[0],v.color[1],v.color[2]}});
    }
  };
  DecorationMeshes meshes;
  for (const auto& entry : parsed) {
    auto& vertices = meshes.tiles[entry.first];
    for (const auto& instance : entry.second)
      place(vertices,instance.model,instance.x,.14f+instance.lift,instance.z,
            instance.scale,instance.yaw);
  }
  if (lod>0) return meshes;
  // One continuous diorama. Keep the approach from +Z clear for the camera.
  auto& village = meshes.village;
  place(village,"building.cottage",0,0,0,1,0);
  place(village,"building.farmhouse",.91f,0,-.04f,1,.35f);
  place(village,"building.cottage",-.84f,0,.06f,.88f,-.65f);
  place(village,"building.cottage",.49f,0,-.82f,.82f,.32f);
  place(village,"tree.broadleaf",-.39f,0,-.27f,1.18f,0);
  place(village,"tree.broadleaf_alt",.41f,0,-.34f,1.08f,.25f);
  place(village,"tree.broadleaf_alt",-1.12f,0,-.16f,.93f,1);
  place(village,"tree.broadleaf",1.19f,0,.15f,.89f,2);
  place(village,"tree.conifer",-.39f,0,-.82f,1.17f,0);
  place(village,"tree.conifer",-.66f,0,-.72f,.8f,0);
  place(village,"tree.conifer",.13f,0,-.70f,.72f,0);
  place(village,"tree.broadleaf_alt",-.69f,0,.73f,.73f,2);
  place(village,"animal.fawn",-.42f,0,.83f,.7f,.6f);
  place(village,"ground.wildflowers",.28f,0,.17f,.85f,-.4f);
  place(village,"ground.flowers",-.22f,0,.19f,1,.7f);
  place(village,"ground.wildflowers",.46f,0,.65f,1.2f,.7f);
  place(village,"ground.flowers",.28f,0,.88f,1.2f,.3f);
  place(village,"ground.wildflowers",-.23f,0,.65f,1,.4f);
  place(meshes.duck,"animal.duckling",0,0,0,.38f,0);
  return meshes;
}
