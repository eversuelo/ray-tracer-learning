#include "core/film.hpp"
#include <fstream>
#include <iostream>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

namespace rt {
namespace core {

Film::Film(int width, int height) 
    : m_width(width), m_height(height), m_pixels(width * height, math::Spectrum(0,0,0)) {}

void Film::add_sample(int x, int y, const math::Spectrum& sample) {
    if (x >= 0 && x < m_width && y >= 0 && y < m_height) {
        m_pixels[y * m_width + x] += sample;
    }
}

void Film::write_ppm(const std::string& filename) const {
    std::ofstream out(filename);
    if (!out) {
        std::cerr << "Error writing " << filename << std::endl;
        return;
    }
    out << "P3\n" << m_width << ' ' << m_height << "\n255\n";
    for (int y = 0; y < m_height; ++y) {
        for (int x = 0; x < m_width; ++x) {
            const math::Spectrum& pixel_color = m_pixels[y * m_width + x];
            float r = pixel_color.x();
            float g = pixel_color.y();
            float b = pixel_color.z();

            // sRGB conversion mapping linear to gamma
            r = math::linear_to_gamma(r);
            g = math::linear_to_gamma(g);
            b = math::linear_to_gamma(b);

            int ir = static_cast<int>(256 * math::Interval(0.000, 0.999).clamp(r));
            int ig = static_cast<int>(256 * math::Interval(0.000, 0.999).clamp(g));
            int ib = static_cast<int>(256 * math::Interval(0.000, 0.999).clamp(b));

            out << ir << ' ' << ig << ' ' << ib << '\n';
        }
    }
}

void Film::write_png(const std::string& filename) const {
    std::vector<unsigned char> data(m_width * m_height * 3);
    for (int y = 0; y < m_height; ++y) {
        for (int x = 0; x < m_width; ++x) {
            const math::Spectrum& pixel_color = m_pixels[y * m_width + x];
            float r = math::linear_to_gamma(pixel_color.x());
            float g = math::linear_to_gamma(pixel_color.y());
            float b = math::linear_to_gamma(pixel_color.z());

            int ir = static_cast<int>(256 * math::Interval(0.000, 0.999).clamp(r));
            int ig = static_cast<int>(256 * math::Interval(0.000, 0.999).clamp(g));
            int ib = static_cast<int>(256 * math::Interval(0.000, 0.999).clamp(b));

            data[(y * m_width + x) * 3 + 0] = ir;
            data[(y * m_width + x) * 3 + 1] = ig;
            data[(y * m_width + x) * 3 + 2] = ib;
        }
    }
    stbi_write_png(filename.c_str(), m_width, m_height, 3, data.data(), m_width * 3);
}

} // namespace core
} // namespace rt
