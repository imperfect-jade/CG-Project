#include "decoration.hpp"
#include "game/river.hpp"
#include "io/obj_model.hpp"
#include "picojson.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>

DecorationPose decoration_pose(const Tile& tile) {
  if (!tile.is_river()) return {tile.edges, tile.rotation};
  // The three bank layouts all start on the west edge, regardless of the
  // shape originally drawn. R only identifies narrow mouths in the art file.
  const auto bend = river_bend(tile);
  DecorationPose pose{{'G','G','R','G','G','G'}, (2 - bend.start + 6) % 6};
  pose.key[2 + bend.span] = 'R';
  return pose;
}

DecorationMeshes build_decorations(const std::filesystem::path& layout, const ArtPack& pack,
                                   const ArtPack& defaults) {
  std::ifstream input(layout);
  picojson::value document;
  if (!input || !picojson::parse(document,input).empty() || !document.is<picojson::object>() ||
      !document.get("templates").is<picojson::object>())
    throw std::runtime_error("Invalid countryside layout");

  std::map<std::string,std::vector<ModelVertex>> models;
  auto load_model = [&](const std::string& slot, const ArtPack& source) {
    models.emplace(slot,read_obj_model(source.models.at(slot),source.directory));
  };
  for (const auto& entry : pack.models) load_model(entry.first,pack);
  DecorationMeshes meshes;
  for (const auto& entry : document.get("templates").get<picojson::object>()) {
    std::array<char,6> edges;
    if (entry.first.size()!=edges.size() || !entry.second.is<picojson::array>())
      throw std::runtime_error("Invalid decoration template");
    std::copy(entry.first.begin(),entry.first.end(),edges.begin());
    auto& vertices = meshes[edges];
    for (const auto& prop : entry.second.get<picojson::array>()) {
      if (!prop.is<picojson::array>() || prop.get<picojson::array>().size()!=5 ||
          !prop.get(0).is<std::string>()) throw std::runtime_error("Invalid decoration instance");
      for (int i=1; i<=4; ++i)
        if (!prop.get(i).is<double>()) throw std::runtime_error("Invalid decoration transform");
      const auto& slot=prop.get(0).get<std::string>();
      if (!models.count(slot)) {
        if (!defaults.models.count(slot)) throw std::runtime_error("Missing model slot: " + slot);
        load_model(slot,defaults);
      }
      const float x=prop.get(1).get<double>(), z=prop.get(2).get<double>();
      const float scale=prop.get(3).get<double>(), yaw=prop.get(4).get<double>();
      const float c=std::cos(yaw), s=std::sin(yaw);
      for (const auto& v : models.at(slot)) {
        const auto& p=v.position;
        const auto& n=v.normal;
        vertices.push_back({{x+scale*(c*p[0]-s*p[2]), .14f+scale*p[1], z+scale*(s*p[0]+c*p[2])},
                            {}, {c*n[0]-s*n[2], n[1], s*n[0]+c*n[2]},
                            {v.color[0],v.color[1],v.color[2]}});
      }
    }
  }
  return meshes;
}
