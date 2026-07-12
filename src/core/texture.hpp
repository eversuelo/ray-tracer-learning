#pragma once
#include "math/math.hpp"
#include <cstdint>
#include <utility>
#include <vector>

namespace rt {
namespace core {

// Textura de albedo evaluable por UV (ad-hoc 2026-07-12; las texturas UV
// "formales" llegan con la entrega posterior a M05). core no hace I/O:
// ImageTexture recibe el buffer ya decodificado (scene_io lo llena).
class Texture {
public:
    virtual ~Texture() = default;
    virtual math::Spectrum value(const math::Vec2& uv) const = 0;
};

class SolidColor : public Texture {
public:
    explicit SolidColor(const math::Spectrum& c) : c_(c) {}
    math::Spectrum value(const math::Vec2&) const override { return c_; }

private:
    math::Spectrum c_;
};

// Imagen RGB8 en sRGB. Convenciones: fila 0 = borde SUPERIOR de la imagen;
// v=0 es el borde INFERIOR (convención OBJ/vt), así que v se voltea al
// muestrear. Wrap repeat, muestreo bilineal, sRGB→lineal con LUT de 256.
class ImageTexture : public Texture {
public:
    ImageTexture(int w, int h, std::vector<uint8_t> rgb8,
                 const math::Spectrum& tint = math::Spectrum(1, 1, 1))
        : w_(w), h_(h), data_(std::move(rgb8)), tint_(tint) {}

    math::Spectrum value(const math::Vec2& uv) const override {
        float u = uv.x() - std::floor(uv.x());
        float v = 1.0f - (uv.y() - std::floor(uv.y())); // flip v (OBJ→fila 0 arriba)

        float x = u * w_ - 0.5f;
        float y = v * h_ - 0.5f;
        int x0 = static_cast<int>(std::floor(x));
        int y0 = static_cast<int>(std::floor(y));
        float fx = x - x0, fy = y - y0;

        math::Spectrum c00 = texel(x0, y0), c10 = texel(x0 + 1, y0);
        math::Spectrum c01 = texel(x0, y0 + 1), c11 = texel(x0 + 1, y0 + 1);
        math::Spectrum top = (1 - fx) * c00 + fx * c10;
        math::Spectrum bot = (1 - fx) * c01 + fx * c11;
        return tint_ * ((1 - fy) * top + fy * bot);
    }

private:
    static const float* srgb_lut() {
        static float lut[256];
        static bool init = false;
        if (!init) {
            for (int i = 0; i < 256; ++i) {
                float c = i / 255.0f;
                lut[i] = c <= 0.04045f ? c / 12.92f
                                       : std::pow((c + 0.055f) / 1.055f, 2.4f);
            }
            init = true;
        }
        return lut;
    }

    math::Spectrum texel(int x, int y) const {
        x = ((x % w_) + w_) % w_;
        y = ((y % h_) + h_) % h_;
        const float* lut = srgb_lut();
        size_t o = 3u * (static_cast<size_t>(y) * w_ + x);
        return math::Spectrum(lut[data_[o]], lut[data_[o + 1]], lut[data_[o + 2]]);
    }

    int w_, h_;
    std::vector<uint8_t> data_;
    math::Spectrum tint_;
};

} // namespace core
} // namespace rt
