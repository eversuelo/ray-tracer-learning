# Qué está implementado del PBR Book (pbrt, 4ª ed.)

Mapa entre la teoría de [*Physically Based Rendering: From Theory to Implementation*](https://www.pbr-book.org/4ed/contents)
(Pharr, Jakob, Humphreys — la referencia principal del proyecto) y el código de este repo.
Cada fila enlaza la sección del libro con los archivos y la decisión (ADR) que la aterrizó.

## Geometría e intersecciones (pbrt §3, §6)

| Tema del libro | Sección | En este repo |
|---|---|---|
| Sistema de coordenadas, rayos, AABBs (slabs) | §3.1, §3.6 | `src/math/math.hpp` (`Ray`, `Interval`, `Aabb` con test de slabs y `pad` anti-degeneración) — ADR-0003 |
| Esferas (cuadrática, normales, UV esférico) | §6.2 | `src/core/sphere.hpp`; radio negativo invierte la normal (esfera hueca, SPEC-E04/B01) |
| Muestreo del ángulo sólido de una esfera (cono) | §6.2.4 | `Sphere::sample/pdf` — habilita esferas emisivas en NEE (ADR-0017) |
| Paralelogramos/quads (plano + coordenadas paramétricas) | §6.5.1 (patrón) | `src/core/quad.hpp` con `sample/pdf` de área (luces de área, ADR-0013) |
| **Mallas de triángulos** (buffers compartidos, triángulo por índices) | §6.5 | `src/core/triangle.hpp`: `TriangleMesh` posee `positions/normals/uvs/indices`; `Triangle` referencia índices — ADR-0019, SPEC-M01 |
| Intersección rayo-triángulo | §6.8 (pbrt usa coordenadas ortonormales; aquí **Möller–Trumbore**, equivalente clásico) | `Triangle::hit` con coordenadas baricéntricas en `rec.uv` |
| Normales de shading vs geométricas | §6.8.3 | Normal geométrica fija `front_face`; la de shading interpola las de vértice (baricéntrica) y solo ilumina |
| Superficie de revolución analítica extra | — (RTNW-style) | `src/core/torus.hpp` (cuártica con Ferrari/Cardano + refinado Newton) |

## Aceleración (pbrt §7)

| Tema | Sección | En este repo |
|---|---|---|
| BVH (construcción por mediana, recorrido iterativo con pila) | §7.3 | `src/core/bvh.hpp` — split por el eje mayor con `nth_element`, array plano de nodos, hojas de ≤2 primitivas; ADR-0018, SPEC-B02. Sin SAH (deuda documentada) |
| BVH anidados (instancia = su propio BVH dentro del BVH del mundo) | §7.1 (agregados) | Cada `mesh` se compila a un `Bvh` propio que entra al BVH del mundo como primitiva (ADR-0019). Medido: malla de 21k tris más rápida que la Cornell analítica a igual spp |

## Radiometría, color y film (pbrt §4, §5)

| Tema | Sección | En este repo |
|---|---|---|
| Radiancia lineal, sin gamma en el pipeline | §4.1–4.2 | Invariante 6: HDR float RGB lineal en `core/film`; sRGB solo al escribir (`src/io/image_writer`) |
| Cámara de lente delgada (profundidad de campo) | §5.2.3 | `src/core/camera.hpp` (`defocus_angle`/`focus_dist`) — ADR-0009, showcase con bokeh |
| Reconstrucción/AA por jitter de subpíxel | §5.4, §8 (parcial) | `Camera::get_ray` con offset aleatorio por muestra (sin filtros de reconstrucción avanzados) |

## Reflexión y materiales (pbrt §9)

| Tema | Sección | En este repo |
|---|---|---|
| BRDF lambertiana (f = albedo/π), pdf coseno | §9.2 | `core/material.hpp` `Lambertian` (+ tests de reciprocidad y f·cos/pdf == albedo) |
| Especular perfecto y refracción (Snell + Schlick) | §9.3, §9.5 | `Metal` (fuzz) y `Dielectric` (Schlick; ratio invertido por `front_face`) |
| **Fresnel conductor exacto (η + iκ por canal)** | §9.3.6 | `core/conductor_complex.hpp` — réplica del curso (ADR-0021, SPEC-R04); test contra F(0°) analítico |
| **Distribución de microfacets Beckmann + Smith G1** | §9.6 (pbrt prefiere Trowbridge-Reitz/GGX; aquí Beckmann por fidelidad al curso) | `conductor_complex.hpp`: D de Beckmann, G1 racional, BRDF = F·G·D/(4·cosθi·cosθo) |
| Muestreo de importancia de la distribución | §9.6.4 (pbrt usa VNDF; aquí D clásica) | `θh = atan(√(−α² ln ξ))`, pdf = D·(ωh·n)/(4|ωo·ωh|). GGX+VNDF queda para SPEC-M02 |
| Texturas de albedo (bilineal, sRGB→lineal) | §10.4 (parcial) | `core/texture.hpp` (`ImageTexture` RGB8 + LUT sRGB, wrap repeat); material `"textured"` |

## Monte Carlo e integradores (pbrt §2 MC, §13–14)

| Tema | Sección | En este repo |
|---|---|---|
| Estimador MC, muestreo por importancia | §2.1–2.2 | Base de todos los integradores; el barrido didáctico de SPEC-R02 lo *mide* (varianza hemisferio > esfera > coseno) |
| Muestreo coseno-hemisférico / hemisferio uniforme | §A.5 | `math::random_on_hemisphere`, `Lambertian::scatter` (coseno vía normal+esfera unitaria, estilo RTiOW); `core/direct_integrators.hpp` implementa los tres estimadores didácticos |
| Iluminación directa (NEE, una muestra de luz) | §13.x / pbrt "direct lighting" | `PathIntegrator::sample_direct_light` + `direct-area` (pdf de área d²/(A·cosθ)) |
| **MIS con power heuristic (β=2)** | §2.2.3, §13.10 | `core/sampling.hpp` `power_heuristic` + combinación BSDF↔luz en `core/integrator.hpp` (ADR-0016) |
| Path tracing iterativo con throughput | §14.1 (pbrt §13.7 en 3ed) | `PathIntegrator::Li` — bucle iterativo, emisión unidireccional con peso MIS |
| **Ruleta rusa sobre el throughput** | §14.1.3 | Desde el rebote 4, solo a caminos atenuados (prob. de supervivencia = max component, piso 0.05) |
| Luces delta (puntuales) sin MIS | §12.2 | `core/point_light.hpp` — contribución determinista f·cosθ·I/d² (SPEC-R00) |
| Integradores intercambiables (arquitectura de plugins) | §1.3 | `IntegratorFactory` (invariante 2, ADR-0020): `path-mis`, `direct-*`, `aov-*` vía `--integrator`/JSON |

## Muestreo y reproducibilidad (pbrt §B)

| Tema | Sección | En este repo |
|---|---|---|
| **RNG PCG32** (el mismo generador que usa pbrt) | §B.2.8 | `math::Rng` — semilla explícita + stream por píxel `(seed, pixel_index)`: render byte-idéntico con 1 o N hilos (ADR-0017). Es la razón principal de que la réplica a 32 spp tenga menos ruido que el original con `rand()` |

## Qué NO está (y dónde quedó anotado)

- **GGX/Trowbridge-Reitz anisotrópico + Schlick F0 + VNDF** — SPEC-M02 (pendiente).
- **Texturas en más materiales, mipmaps, filtrado EWA** (§10) — solo bilineal en lambertian.
- **Alpha cutout** para follaje de cards (§10) — los árboles de cards se excluyen de las escenas.
- Render espectral (§4.5), volúmenes (§11, §14.2), BDPT/MLT (§13-14 avanzado), denoising — no-objetivos declarados en `CLAUDE.md`.
- SAH en el BVH (§7.3.2) e `intersect_p` dedicado para shadow rays — deuda de ADR-0018.
- GPU (§15 *Wavefront Rendering on GPUs*): en el repo hermano [`../rayo-vk`](../rayo-vk) — ray queries en compute (megakernel, no wavefront), acumulación progresiva; pendiente del toolchain.

## Cómo verlo funcionando

```bash
# La galería del README sale de estas escenas:
./build/rayo render scenes/replica/r05-path-mis.json --spp 32 --depth 10   # MIS + Beckmann η/κ
./build/rayo render scenes/replica/cornell-esferas.json --integrator direct-cosine --spp 512
./build/rayo render scenes/qilin-studio.json                               # mallas + texturas + BVH
```
