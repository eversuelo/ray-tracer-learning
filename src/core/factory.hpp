#pragma once
#include "math/math.hpp"
#include "core/paramset.hpp"
#include "core/hittable.hpp"
#include "core/material.hpp"
#include "core/sphere.hpp"
#include "core/quad.hpp"
#include "core/torus.hpp"
#include "core/point_light.hpp"
#include "core/conductor_complex.hpp"
#include "core/integrator.hpp"
#include "core/direct_integrators.hpp"
#include <string>
#include <unordered_map>
#include <vector>
#include <algorithm>
#include <functional>
#include <memory>

// Factories de figuras, materiales e integradores (invariante 2 / ADR-0006,
// 0007, 0020). El parser NUNCA ramifica por tipo concreto: registra parámetros
// ya parseados en un ParamSet (core/paramset.hpp) y delega la construcción a la
// factory. Añadir una figura, material o integrador nuevo se reduce a un
// register_type() aquí; el parser genérico no se toca.
namespace rt {
namespace core {

using MaterialCreator = std::function<std::shared_ptr<Material>(const ParamSet&)>;
using ShapeCreator = std::function<std::shared_ptr<Hittable>(const ParamSet&, std::shared_ptr<Material>)>;
using IntegratorCreator = std::function<std::shared_ptr<Integrator>(const ParamSet&)>;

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

// Factory de integradores (SPEC-R00 / ADR-0020). El backend construye el
// estimador por nombre ("path-mis" default) con los parámetros del bloque
// JSON `render.integrator` ya volcados a un ParamSet.
class IntegratorFactory {
public:
    static IntegratorFactory& instance() { static IntegratorFactory f; return f; }
    void register_type(const std::string& name, IntegratorCreator c) { creators_[name] = std::move(c); }
    bool has(const std::string& name) const { return creators_.count(name) > 0; }
    std::shared_ptr<Integrator> create(const std::string& name, const ParamSet& p) const {
        auto it = creators_.find(name);
        if (it == creators_.end()) return nullptr;
        return it->second(p);
    }
    // Nombres registrados (ordenados) — para mensajes de error del CLI.
    std::vector<std::string> names() const {
        std::vector<std::string> out;
        out.reserve(creators_.size());
        for (const auto& kv : creators_) out.push_back(kv.first);
        std::sort(out.begin(), out.end());
        return out;
    }

private:
    std::unordered_map<std::string, IntegratorCreator> creators_;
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

    // Conductor Beckmann + Fresnel complejo η/κ (SPEC-R04 / ADR-0021).
    // Defaults: oro del curso, α=0.3.
    mf.register_type("conductor_complex", [](const ParamSet& p) -> std::shared_ptr<Material> {
        math::Spectrum eta = p.vec3("eta", math::Spectrum(1.66058f, 0.88143f, 0.521467f));
        math::Spectrum kappa = p.vec3("kappa", math::Spectrum(9.2282f, 6.27077f, 4.83803f));
        float alpha = p.number("alpha", 0.3f);
        return std::make_shared<ConductorComplex>(eta, kappa, alpha);
    });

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

    // Luz puntual delta (SPEC-R00, mínima para R04): center + material emisivo
    // (emit = intensidad radiante I en W/sr).
    sf.register_type("point_light", [](const ParamSet& p, std::shared_ptr<Material> m) -> std::shared_ptr<Hittable> {
        math::Point3 center = p.vec3("center", math::Point3(0, 0, 0));
        return std::make_shared<PointLight>(center, m);
    });

    // ----- Integradores (SPEC-R00 / ADR-0020) -----
    auto& itf = IntegratorFactory::instance();

    auto path = [](const ParamSet&) -> std::shared_ptr<Integrator> {
        return std::make_shared<PathIntegrator>();
    };
    itf.register_type("path-mis", path);
    itf.register_type("path", path); // alias histórico (escenas pre-R00 usan "path")

    itf.register_type("direct-hemisphere", [](const ParamSet&) -> std::shared_ptr<Integrator> {
        return std::make_shared<DirectDirectionalIntegrator>(DirectDirectionalIntegrator::Strategy::Hemisphere);
    });
    itf.register_type("direct-sphere", [](const ParamSet&) -> std::shared_ptr<Integrator> {
        return std::make_shared<DirectDirectionalIntegrator>(DirectDirectionalIntegrator::Strategy::Sphere);
    });
    itf.register_type("direct-cosine", [](const ParamSet&) -> std::shared_ptr<Integrator> {
        return std::make_shared<DirectDirectionalIntegrator>(DirectDirectionalIntegrator::Strategy::Cosine);
    });
    itf.register_type("direct-area", [](const ParamSet&) -> std::shared_ptr<Integrator> {
        return std::make_shared<DirectAreaIntegrator>();
    });

    // AOVs (P1): defaults de tmin/tmax = literales del curso.
    itf.register_type("aov-distance", [](const ParamSet& p) -> std::shared_ptr<Integrator> {
        return std::make_shared<AovDistanceIntegrator>(p.number("tmin", 144.676098f),
                                                       p.number("tmax", 304.110891f));
    });
    itf.register_type("aov-normal", [](const ParamSet&) -> std::shared_ptr<Integrator> {
        return std::make_shared<AovNormalIntegrator>();
    });
}

} // namespace core
} // namespace rt
