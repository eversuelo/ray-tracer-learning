#pragma once

#include "math/math.hpp"
#include <vector>
#include <string>

namespace rt {
namespace core {

class Film {
public:
    Film(int width, int height);

    void add_sample(int x, int y, const math::Spectrum& sample);
    void write_ppm(const std::string& filename) const;
    void write_png(const std::string& filename) const;

    int width() const { return m_width; }
    int height() const { return m_height; }

    const math::Spectrum& pixel(int x, int y) const { return m_pixels[y * m_width + x]; }

private:
    int m_width;
    int m_height;
    std::vector<math::Spectrum> m_pixels;
};

} // namespace core
} // namespace rt
