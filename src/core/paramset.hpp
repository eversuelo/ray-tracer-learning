#pragma once
#include "math/math.hpp"
#include <string>
#include <unordered_map>
#include <vector>

// ParamSet — contenedor agnóstico de parámetros (extraído de factory.hpp en
// SPEC-R00 para que Scene/RenderSettings transporten los parámetros del
// integrador sin arrastrar todas las factories). core no depende de JSON
// (invariante 1): scene_io lo rellena desde nlohmann::json.
namespace rt {
namespace core {

class ParamSet {
public:
    void set(const std::string& key, std::vector<float> values) { data_[key] = std::move(values); }
    bool has(const std::string& key) const { return data_.count(key) > 0; }

    // Parámetros de texto (p. ej. "path" de una malla — SPEC-M01).
    void set_string(const std::string& key, std::string value) { strings_[key] = std::move(value); }
    bool has_string(const std::string& key) const { return strings_.count(key) > 0; }

    std::string string(const std::string& key, const std::string& def) const {
        auto it = strings_.find(key);
        return it == strings_.end() ? def : it->second;
    }

    float number(const std::string& key, float def) const {
        auto it = data_.find(key);
        if (it == data_.end() || it->second.empty()) return def;
        return it->second[0];
    }

    math::Vec3 vec3(const std::string& key, const math::Vec3& def) const {
        auto it = data_.find(key);
        if (it == data_.end() || it->second.size() < 3) return def;
        return math::Vec3(it->second[0], it->second[1], it->second[2]);
    }

private:
    std::unordered_map<std::string, std::vector<float>> data_;
    std::unordered_map<std::string, std::string> strings_;
};

} // namespace core
} // namespace rt
