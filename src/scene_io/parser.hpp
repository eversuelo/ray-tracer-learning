#pragma once
#include <string>
#include <memory>
#include "core/scene.hpp"

namespace rt {
namespace scene_io {

class Parser {
public:
    static bool load_json(const std::string& filename, core::Scene& out_scene);
};

} // namespace scene_io
} // namespace rt
