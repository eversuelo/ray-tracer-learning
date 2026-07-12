#pragma once
#include "math/math.hpp"
#include "core/hittable.hpp"
#include "core/material.hpp"
#include "core/sphere.hpp"
#include "core/quad.hpp"
#include "core/torus.hpp"
#include <string>
#include <unordered_map>
#include <vector>
#include <functional>
#include <memory>

// Factories de figuras y materiales (invariante 2 / ADR-0006, 0007). El parser
// NUNCA ramifica por tipo concreto: registra parámetros ya parseados en un
// ParamSet y delega la construcción a la factory. Añadir una figura o material
// nuevo se reduce a un register_type() aquí; el parser genérico no se toca.
//
// core no depende de JSON (invariante 1): ParamSet es un contenedor agnóstico
// que scene_io rellena desde nlohmann::json.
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

using MaterialCreator = std::function<std::shared_ptr<Material>(const ParamSet&)>;
using ShapeCreator = std::function<std::shared_ptr<Hittable>(const ParamSet&, std::shared_ptr<Material>)>;

class MaterialFactory {
public:
    static MaterialFactory& instance() { static MaterialFactory f; return f; }
    void register_type(const std::string& name, MaterialCreator c) { creators_[name] = std::move(c); }
    bool has(const std::string& name) const { return creators_.count(name) > 0; }
    // Devuelve nullptr si el tipo no está registrado; el parser reporta el error
    // con el nombre del tipo (nunca un crash).
    std::shared_ptr<Material> create(const std::string& name, const ParamSet& p) const {
        auto it = creators_.find(name);
        if (it == creators_.end()) return nullptr;
        return it->second(p);
    }

private:
    std::unordered_map<std::string, MaterialCreator> creators_;
};

class ShapeFactory {
public:
    static ShapeFactory& instance() { static ShapeFactory f; return f; }
    void register_type(const std::string& name, ShapeCreator c) { creators_[name] = std::move(c); }
    bool has(const std::string& name) const { return creators_.count(name) > 0; }
    std::shared_ptr<Hittable> create(const std::string& name, const ParamSet& p, std::shared_ptr<Material> mat) const {
        auto it = creators_.find(name);
        if (it == creators_.end()) return nullptr;
        return it->second(p, mat);
    }

private:
    std::unordered_map<std::string, ShapeCreator> creators_;
};

// Registro de los tipos integrados. Idempotente: seguro llamarla varias veces.
inline void register_builtin_types() {
    static bool done = false;
    if (done) return;
    done = true;

    auto& mf = MaterialFactory::instance();

    auto lambertian = [](const ParamSet& p) -> std::shared_ptr<Material> {
        // base_color tiene precedencia sobre albedo (compat con el parser previo).
        math::Spectrum albedo = p.vec3("base_color", p.vec3("albedo", math::Spectrum(0.5f, 0.5f, 0.5f)));
        return std::make_shared<Lambertian>(albedo);
    };
    mf.register_type("lambertian", lambertian);
    mf.register_type("principled", lambertian);

    mf.register_type("metal", [](const ParamSet& p) -> std::shared_ptr<Material> {
        math::Spectrum albedo = p.vec3("albedo", math::Spectrum(1.0f, 1.0f, 1.0f));
        float fuzz = p.number("fuzz", 0.0f);
        return std::make_shared<Metal>(albedo, fuzz);
    });

    mf.register_type("dielectric", [](const ParamSet& p) -> std::shared_ptr<Material> {
        return std::make_shared<Dielectric>(p.number("ior", 1.5f));
    });

    auto light = [](const ParamSet& p) -> std::shared_ptr<Material> {
        // radiance tiene precedencia sobre emit (compat con el parser previo).
        math::Spectrum emit = p.vec3("radiance", p.vec3("emit", math::Spectrum(1.0f, 1.0f, 1.0f)));
        return std::make_shared<DiffuseLight>(emit);
    };
    mf.register_type("diffuse_light", light);
    mf.register_type("emissive", light);

    auto& sf = ShapeFactory::instance();

    sf.register_type("sphere", [](const ParamSet& p, std::shared_ptr<Material> m) -> std::shared_ptr<Hittable> {
        math::Point3 center = p.vec3("center", math::Point3(0, 0, 0));
        float radius = p.number("radius", 1.0f);
        return std::make_shared<Sphere>(center, radius, m);
    });

    sf.register_type("quad", [](const ParamSet& p, std::shared_ptr<Material> m) -> std::shared_ptr<Hittable> {
        math::Point3 Q = p.vec3("Q", math::Point3(0, 0, 0));
        math::Vec3 U = p.vec3("u", math::Vec3(1, 0, 0));
        math::Vec3 V = p.vec3("v", math::Vec3(0, 1, 0));
        return std::make_shared<Quad>(Q, U, V, m);
    });

    sf.register_type("torus", [](const ParamSet& p, std::shared_ptr<Material> m) -> std::shared_ptr<Hittable> {
        math::Point3 center = p.vec3("center", math::Point3(0, 0, 0));
        math::Vec3 axis = p.vec3("axis", math::Vec3(0, 1, 0)); // +Y por defecto
        float major = p.number("major_radius", 1.0f);
        float minor = p.number("minor_radius", 0.3f);
        return std::make_shared<Torus>(center, axis, major, minor, m);
    });
}

} // namespace core
} // namespace rt
