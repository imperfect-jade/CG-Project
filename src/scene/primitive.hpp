#pragma once
#include "io/obj_model.hpp"
#include "scene/scene_object.hpp"

#include <array>
#include <string_view>
#include <vector>

constexpr int primitive_count = 6;
inline constexpr std::array<std::array<float, 3>, 8> object_color_presets{{
    {{1.f, 1.f, 1.f}},
    {{.86f, .32f, .27f}},
    {{.96f, .76f, .28f}},
    {{.40f, .72f, .43f}},
    {{.33f, .60f, .82f}},
    {{.62f, .44f, .30f}},
    {{.62f, .65f, .68f}},
    {{.86f, .55f, .72f}},
}};

const char* primitive_resource(PrimitiveKind kind);
bool primitive_from_resource(std::string_view resource, PrimitiveKind& kind);
std::vector<ModelVertex> make_primitive_mesh(PrimitiveKind kind,
                                             std::array<float, 3> color = {1.f, 1.f, 1.f});
