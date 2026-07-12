# 04 — Bibliografía

Marcado con 🆓 = disponible gratis y legal en línea. Prioridad de compra si hay presupuesto:
*Real-Time Rendering 4e* (lo demás esencial es gratis).

## Fundamentales (columna vertebral)

- 🆓 **Pharr, Jakob, Humphreys — *Physically Based Rendering: From Theory to Implementation*, 4ª ed.** — https://www.pbr-book.org/ — la referencia teórica del proyecto. Capítulos usados: 1–7, 9, 12, 13, 15.
- 🆓 **Shirley et al. — serie *Ray Tracing in One Weekend*** (libros 1–3) — https://raytracing.github.io/ — la rampa de entrada práctica (M1) y el puente a Monte Carlo (libro 3, M2).
- **Akenine-Möller, Haines, Hoffman et al. — *Real-Time Rendering*, 4ª ed.** — caps. 9 (Physically Based Shading) y 26 (Real-Time Ray Tracing); recursos en https://www.realtimerendering.com/
- 🆓 **Haines & Akenine-Möller (eds.) — *Ray Tracing Gems* I (2019) y II (2021)** — PDFs gratuitos vía NVIDIA Developer / Apress open access — https://www.realtimerendering.com/raytracinggems/

## Matemáticas y fundamentos

- 🆓 Dunn & Parberry — *3D Math Primer for Graphics and Game Development* — https://gamemath.com/
- 🆓 Scratchapixel — https://www.scratchapixel.com/ — geometría, generación de rayos, introducción a ray tracing.
- Marschner & Shirley — *Fundamentals of Computer Graphics*, 5ª ed. — texto de curso, referencia.
- 🆓 TU Wien Rendering Course (Zsolnai-Fehér) — YouTube — curso completo en video, ideal para licenciatura.

## PBR, BRDFs y Monte Carlo (papers y notas)

- 🆓 Kajiya — *The Rendering Equation*, SIGGRAPH 1986.
- 🆓 Cook & Torrance — *A Reflectance Model for Computer Graphics*, 1982.
- 🆓 Walter et al. — *Microfacet Models for Refraction through Rough Surfaces*, EGSR 2007 (GGX).
- 🆓 Heitz — *Understanding the Masking-Shadowing Function in Microfacet-Based BRDFs*, JCGT 2014 — https://jcgt.org/
- 🆓 Karis — *Real Shading in Unreal Engine 4*, SIGGRAPH 2013 course — https://www.selfshadow.com/publications/s2013-shading-course/
- 🆓 Veach — *Robust Monte Carlo Methods for Light Transport Simulation* (tesis, Stanford 1997) — la fuente de MIS.
- 🆓 Google — *Physically Based Rendering in Filament* — https://google.github.io/filament/Filament.html — la mejor exposición aplicada de BRDF/unidades físicas.
- 🆓 Boksánszky — *Crash Course in BRDF Implementation* — https://boksajak.github.io/ — código de referencia para validar el tuyo.

## Vulkan y GPU

- 🆓 Vulkan Tutorial — https://vulkan-tutorial.com/ — base de la API hasta compute.
- 🆓 VkGuide — https://vkguide.dev/ — inicialización moderna, VMA, loop de render.
- 🆓 Khronos *Vulkan Guide* — https://github.com/KhronosGroup/Vulkan-Guide
- 🆓 Sascha Willems — *Vulkan Examples* — https://github.com/SaschaWillems/Vulkan (ver `computeraytracing`).
- 🆓 NVIDIA nvpro-samples — *vk_raytracing_tutorial_KHR* — https://github.com/nvpro-samples/vk_raytracing_tutorial_KHR — BLAS/TLAS, ray query y RT pipeline.
- 🆓 AMD GPUOpen — *Vulkan Memory Allocator* — https://gpuopen.com/vulkan-memory-allocator/

## Cámara física, exposición y tone mapping (M7)

- 🆓 Kolb, Mitchell & Hanrahan — *A Realistic Camera Model for Computer Graphics*, SIGGRAPH 1995.
- 🆓 Lagarde & de Rousiers — *Moving Frostbite to Physically Based Rendering 3.0* — exposición, EV100, unidades de luz.
- 🆓 Narkowicz — *ACES Filmic Tone Mapping Curve* (blog) — el fit práctico.
- 🆓 PBRT 4ª ed., cap. 5 — *Cameras and Film*.

## Mallas y aceleración

- 🆓 Möller & Trumbore — *Fast, Minimum Storage Ray-Triangle Intersection*, JGT 1997.
- 🆓 Wald — *On fast Construction of SAH-based Bounding Volume Hierarchies*, 2007 (opcional).
- 🆓 tinyobjloader — https://github.com/tinyobjloader/tinyobjloader · cgltf — https://github.com/jkuhlmann/cgltf

## Arquitectura de software (repaso dirigido)

- Martin — *Clean Architecture* (límites, plugins) · Gregory — *Game Engine Architecture* (organización de subsistemas).
- 🆓 PBRT cap. 1 — cómo estructura pbrt su propio sistema (léelo como caso de estudio, no como plantilla).

## Herramientas citadas en ADRs

Catch2 · CLI11 · stb · GLFW · Dear ImGui · volk · vk-bootstrap · glslc/shaderc ·
🆓 NVIDIA FLIP (comparador perceptual de imágenes) — https://github.com/NVlabs/flip

## Mapa: implementación → fuente primaria

| Implementación | Fuente primaria | Apoyo |
|---|---|---|
| Math + primera imagen (F0) | 3D Math Primer; Scratchapixel Geometry | Marschner-Shirley 2, 6–7 |
| Ray tracer CPU básico (F1) | RTiOW libro 1 | Scratchapixel; TU Wien 1–5 |
| Path tracing PBR (F2) | PBRT 2, 4, 9, 12, 13 + RTiOW libro 3 | Kajiya 86; Walter 07; Heitz 14; Filament; Boksánszky |
| Escenas + CLI + goldens (F3) | ADRs 0002–0006, 0011, 0012; PBRT 1 | Clean Architecture; json-schema.org |
| Mallas + BVH (F4) | PBRT 6–7 | Möller-Trumbore 97; RT: The Next Week; Wald 07 |
| GPU offline compute (F5) | vulkan-tutorial; vkguide; Willems | PBRT 15; VMA; Khronos Vulkan Guide |
| Tiempo real (F6) | nvpro vk_raytracing_tutorial_KHR | RT Gems I/II; RTR4 cap. 26 |
| Física: cámara/exposición/rig (F7) | PBRT 5; Frostbite (Lagarde) | Kolb 95; Filament units; Narkowicz ACES |
