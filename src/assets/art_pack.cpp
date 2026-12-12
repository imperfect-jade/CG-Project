#include "art_pack.hpp"
#include "picojson.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <stdexcept>

namespace fs = std::filesystem;
namespace {
const picojson::value& field(const picojson::value& object, const std::string& key) {
  if (!object.is<picojson::object>() || !object.contains(key))
    throw std::runtime_error("Missing " + key);
  return object.get(key);
}
float coefficient(const picojson::value& value) {
  if (!value.is<double>() || !(value.get<double>() >= 0 && value.get<double>() <= 1))
    throw std::runtime_error("Invalid material coefficient");
  return static_cast<float>(value.get<double>());
}
std::string string_value(const picojson::value& obj, const std::string& key) {
  const auto& value = field(obj,key);
  if (!value.is<std::string>() || value.get<std::string>().empty())
    throw std::runtime_error("Invalid " + key);
  return value.get<std::string>();
}
}

fs::path pack_file(const fs::path& root, const fs::path& base, const std::string& name,
                   const char* extension) {
  const fs::path path = fs::u8path(name);
  const auto resolved = fs::weakly_canonical(base/path);
  const auto relative = resolved.lexically_relative(fs::canonical(root));
  if (path.has_root_path() || path.extension() != extension || relative.empty() ||
      *relative.begin() == ".." || !fs::is_regular_file(resolved))
    throw std::runtime_error("Invalid asset path: " + name);
  return resolved;
}

ArtPack read_art_pack(const fs::path& directory) {
  ArtPack pack;
  pack.directory = directory;
  pack.id = directory.filename().u8string();
  try {
    std::ifstream input(directory/"manifest.json", std::ios::binary);
    picojson::value root;
    const std::string source{std::istreambuf_iterator<char>(input),{}};
    std::string parse_error;
    const auto end = picojson::parse(root,source.begin(),source.end(),&parse_error);
    if (!input || !parse_error.empty() ||
        std::any_of(end,source.end(),[](unsigned char c){ return !std::isspace(c); }))
      throw std::runtime_error("Invalid manifest");
    const auto& version = field(root,"format_version");
    if (!version.is<double>() || version.get<double>() != 1) throw std::runtime_error("Unsupported format");
    pack.id = string_value(root,"id");
    pack.name = string_value(root,"name");
    const auto& terrain = field(root,"terrain");
    for (int i=0; i<4; ++i) {
      const auto& surface = field(terrain,std::string(1,"GFWV"[i]));
      auto& material = pack.terrain[i];
      material.texture = pack_file(directory,directory,string_value(surface,"texture"),".png");
      if (i==2 && surface.contains("bank"))
        pack.bank_texture = pack_file(directory,directory,string_value(surface,"bank"),".png");
      const auto& diffuse = field(surface,"diffuse");
      if (!diffuse.is<picojson::array>() || diffuse.get<picojson::array>().size()!=3)
        throw std::runtime_error("Invalid diffuse");
      for (int c=0; c<3; ++c) material.diffuse[c] = coefficient(diffuse.get(c));
      material.specular = coefficient(field(surface,"specular"));
    }
    if (root.contains("backgrounds"))
      pack.board_background = pack_file(directory,directory,string_value(root.get("backgrounds"),"board"),".png");
    if (root.contains("models")) {
      const auto& models = root.get("models");
      if (!models.is<picojson::object>()) throw std::runtime_error("Invalid models");
      for (const auto& entry : models.get<picojson::object>())
        pack.models.emplace(entry.first, pack_file(directory, directory, string_value(models,entry.first), ".obj"));
    }
  } catch (const std::exception& err) { pack.error = err.what(); }
  return pack;
}

std::vector<ArtPack> discover_art_packs(const fs::path& directory) {
  std::vector<ArtPack> packs;
  std::error_code ec;
  for (const auto& entry : fs::directory_iterator(directory,ec))
    if (entry.is_directory()) packs.push_back(read_art_pack(entry.path()));
  std::sort(packs.begin(),packs.end(),[](const ArtPack& a,const ArtPack& b){return a.id<b.id;});
  for (size_t i=1; i<packs.size(); ++i)
    if (packs[i-1].id == packs[i].id) packs[i-1].error = packs[i].error = "Duplicate pack id";
  // Keep the default first, followed by the other packs in ID order.
  std::stable_partition(packs.begin(),packs.end(),[](const ArtPack& pack){ return pack.id=="valley"; });
  return packs;
}
