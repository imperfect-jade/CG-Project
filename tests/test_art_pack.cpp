#include "assets/art_pack.hpp"
#include <algorithm>
#include <cassert>
#include <fstream>

int main(int argc, char** argv) {
  assert(argc == 2);
  namespace fs = std::filesystem;
  const fs::path packs = fs::u8path(argv[1]);
  const auto catalog = discover_art_packs(packs);
  for (const auto& pack : catalog) assert(pack.error.empty() && !pack.name.empty());
  for (const auto* id : {"cozy", "orchard", "test_placeholder"}) {
    const auto pack = std::find_if(catalog.begin(), catalog.end(),
                                   [id](const auto& entry) { return entry.id == id; });
    assert(pack != catalog.end());
    if (pack->id == "cozy") {
      assert(pack->terrain[2].texture.filename() == "water.png");
      assert(pack->terrain[2].specular == .2f);
    }
  }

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
