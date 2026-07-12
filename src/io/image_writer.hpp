#pragma once
#include "core/film.hpp"
#include <string>

// Escritura de imágenes (PPM / PNG). Vive FUERA de core (invariante 1): core
// solo conoce el framebuffer HDR lineal; la conversión a sRGB y el I/O de
// disco (incluido stb_image_write) quedan en esta capa.
namespace rt {
namespace io {

void write_ppm(const core::Film& film, const std::string& filename);
void write_png(const core::Film& film, const std::string& filename);

} // namespace io
} // namespace rt
