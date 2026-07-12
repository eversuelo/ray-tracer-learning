#include "io/image_writer.hpp"
#include "math/math.hpp"
#include <fstream>
#include <iostream>
#include <vector>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "io/stb_image_write.h"

namespace rt {
namespace io {

namespace {
// Conversión lineal → sRGB (gamma) + cuantización a 8 bits. sRGB solo aquí,
// al escribir (invariante 6); el pipeline permanece en radiancia lineal.
inline int to_byte(float linear) {
    float g = math::linear_to_gamma(linear);
    return static_cast<int>(256 * math::Interval(0.000f, 0.999f).clamp(g));
}
} // namespace

void write_ppm(const core::Film& film, const std::string& filename) {
    std::ofstream out(filename);
    if (!out) {
        std::cerr << "Error writing " << filename << std::endl;
        return;
    }
    const int w = film.width();
    const int h = film.height();
    out << "P3\n" << w << ' ' << h << "\n255\n";
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const math::Spectrum& c = film.pixel(x, y);
            out << to_byte(c.x()) << ' ' << to_byte(c.y()) << ' ' << to_byte(c.z()) << '\n';
        }
    }
}

void write_png(const core::Film& film, const std::string& filename) {
    const int w = film.width();
    const int h = film.height();
    std::vector<unsigned char> data(static_cast<size_t>(w) * h * 3);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const math::Spectrum& c = film.pixel(x, y);
            size_t idx = (static_cast<size_t>(y) * w + x) * 3;
            data[idx + 0] = static_cast<unsigned char>(to_byte(c.x()));
            data[idx + 1] = static_cast<unsigned char>(to_byte(c.y()));
            data[idx + 2] = static_cast<unsigned char>(to_byte(c.z()));
        }
    }
    stbi_write_png(filename.c_str(), w, h, 3, data.data(), w * 3);
}

} // namespace io
} // namespace rt
