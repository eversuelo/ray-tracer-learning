#include "core/film.hpp"

namespace rt {
namespace core {

Film::Film(int width, int height)
    : m_width(width), m_height(height), m_pixels(width * height, math::Spectrum(0,0,0)) {}

void Film::add_sample(int x, int y, const math::Spectrum& sample) {
    if (x >= 0 && x < m_width && y >= 0 && y < m_height) {
        m_pixels[y * m_width + x] += sample;
    }
}

} // namespace core
} // namespace rt
