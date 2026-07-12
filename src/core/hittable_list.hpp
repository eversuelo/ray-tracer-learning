#pragma once
#include "core/hittable.hpp"
#include <vector>
#include <memory>

namespace rt {
namespace core {

class HittableList : public Hittable {
public:
    std::vector<std::shared_ptr<Hittable>> objects;

    HittableList() {}
    HittableList(std::shared_ptr<Hittable> object) { add(object); }

    void clear() { objects.clear(); }
    void add(std::shared_ptr<Hittable> object) { objects.push_back(object); }

    bool hit(const math::Ray& r, math::Interval ray_t, HitRecord& rec) const override {
        HitRecord temp_rec;
        bool hit_anything = false;
        auto closest_so_far = ray_t.max;

        for (const auto& object : objects) {
            if (object->hit(r, math::Interval(ray_t.min, closest_so_far), temp_rec)) {
                hit_anything = true;
                closest_so_far = temp_rec.t;
                rec = temp_rec;
            }
        }

        return hit_anything;
    }

    math::Aabb bounds() const override {
        math::Aabb box; // vacía = identidad de la unión
        for (const auto& object : objects)
            box = math::Aabb(box, object->bounds());
        return box;
    }

    ShapeSample sample(const math::Point3& ref, math::Rng& rng) const override {
        if (objects.empty()) return ShapeSample{};
        auto int_random = static_cast<size_t>(math::random_float(rng, 0.0f, 0.999999f) * objects.size());
        auto s = objects[int_random]->sample(ref, rng);
        s.select_pdf /= static_cast<float>(objects.size()); // prob. de elegir ESTA luz
        return s;
    }

    ShapeSample sample_area(const math::Point3& ref, math::Rng& rng) const override {
        if (objects.empty()) return ShapeSample{};
        auto int_random = static_cast<size_t>(math::random_float(rng, 0.0f, 0.999999f) * objects.size());
        auto s = objects[int_random]->sample_area(ref, rng);
        s.select_pdf /= static_cast<float>(objects.size());
        return s;
    }

    float pdf(const math::Point3& ref, const math::Vec3& wi) const override {
        if (objects.empty()) return 0.0f;
        auto weight = 1.0f / objects.size();
        auto sum = 0.0f;
        for (const auto& object : objects)
            sum += weight * object->pdf(ref, wi);
        return sum;
    }
};

} // namespace core
} // namespace rt
