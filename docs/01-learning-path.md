# 01 — Learning Path: de cero a ray tracer PBR en tiempo real

Ruta para un estudiante de licenciatura (Ing. en Computación) con programación sólida pero sin
experiencia previa en gráficos. Cada módulo produce código que se queda en el proyecto: no hay
ejercicios desechables. Los módulos M0–M7 mapean 1:1 con las fases F0–F7 del roadmap
(`03-instrucciones-proyecto.md`).

**Prerrequisitos**: álgebra lineal básica (vectores, matrices), cálculo (integrales, lo suficiente para
entender ∫ sobre hemisferio), probabilidad básica (esperanza, varianza, PDF), C++ intermedio.
Si algo falla, el M0 lo repara sobre la marcha.

## Resumen

| Módulo | Tema | Semanas (~10 h/sem) | Entregable |
|---|---|---|---|
| M0 | Matemáticas y fundamentos de imagen | 2–3 | `rt::math` con tests + primera imagen PPM/PNG |
| M1 | Primer ray tracer CPU (offline) | 3–4 | Escena final de *Ray Tracing in One Weekend* + CLI mínima |
| M2 | PBR real: radiometría, Monte Carlo, path tracing | 4–6 | Path tracer con GGX que pasa el *white furnace test* |
| M3 | Arquitectura, formato de escena y CLI | 2–3 | `rayo render/validate/info` + schema versionado |
| M4 | Mallas de triángulos y BVH | 3–4 | Stanford Bunny renderizado + benchmark BVH |
| M5 | Vulkan compute: offline GPU | 4–6 | Paridad visual CPU↔GPU en escenas golden |
| M6 | Tiempo real: `rayo view` | 4–6 | Viewer interactivo con acumulación progresiva |
| M7 | Parametrización física | 2–4 | Escena "cámara en coche": foto con motion blur + modo interactivo con exposición |

Total realista: **24–36 semanas** (6–9 meses a tiempo parcial). Es normal que M2 y M5 se sientan
cuesta arriba: son los dos saltos conceptuales grandes (matemáticas y GPU).

**Cómo estudiar PBRT sin ahogarse**: pbr-book.org (4ª ed., gratis) es enciclopédico. No lo leas lineal:
entra por el capítulo que el módulo indique, lee la teoría, cierra el libro e implementa tu versión.
Copiar el código de pbrt te roba el aprendizaje y su arquitectura es más compleja que la nuestra.

---

## M0 — Matemáticas y fundamentos de imagen

**Objetivo**: construir `rt::math` desde cero (es tu librería para todo el proyecto) y entender qué es
una imagen lineal.

**Temas**
- Vectores: producto punto (proyección, coseno del ángulo), producto cruz (normales, bases), normalización.
- Puntos vs vectores vs normales (por qué las normales se transforman con la inversa transpuesta).
- Matrices 4×4: transformaciones afines (traslación, rotación, escala), composición, inversa, column-major.
- Sistemas de coordenadas y cambio de base; convención del proyecto: mano derecha, +Y arriba, cámara mira −Z.
- El rayo `p(t) = o + t·d`; parametrización e intervalos válidos `[t_min, t_max]`.
- Intersección analítica rayo–esfera (discriminante) y rayo–plano; derivarlas a mano en papel.
- AABB e intersección por *slab method* (base del BVH en M4).
- `reflect` y `refract` (ley de Snell) como operaciones vectoriales.
- Color: espacio lineal vs sRGB, por qué la gamma se aplica solo al final; formato PPM y PNG.

**Bibliografía**
- *3D Math Primer for Graphics and Game Development* (Dunn & Parberry) — gratis en gamemath.com, caps. 1–6 y 8.
- Scratchapixel: secciones "Geometry" y "Ray-Tracing: Generating Camera Rays".
- *Fundamentals of Computer Graphics* (Marschner & Shirley), caps. 2, 6, 7 — referencia.
- PBRT 4ª ed., cap. 3 "Geometry and Transformations" — solo como consulta, no lineal.

**Entregable**: módulo `src/math` header-only con tests Catch2 (inversa de Mat4, reflect/refract con
casos límite, slab test de AABB, transformación de normales) + `rayo render --demo` que escribe un
degradado a PNG pasando por el pipeline lineal→sRGB.

**Checkpoint**
- [ ] Puedes derivar la intersección rayo–esfera en papel sin ver el libro.
- [ ] Explicas en 3 frases por qué se hace gamma al final y no antes.
- [ ] Tests de math en verde con sanitizers activos.

---

## M1 — Primer ray tracer CPU (offline)

**Objetivo**: tener un ray tracer funcional estilo *Ray Tracing in One Weekend* (RTiOW). Aún no es
PBR riguroso; es la base intuitiva que M2 formaliza.

**Temas**
- Pipeline de un ray tracer: por cada píxel → generar rayo → intersecar escena → shading → acumular.
- Cámara pinhole: del píxel `(i,j)` al rayo en espacio mundo; FOV vertical; cámara posicionable (look-at).
- Lista de objetos y "hit más cercano"; `HitRecord` (t, punto, normal, front-face, material).
- Antialiasing por supersampling (varias muestras por píxel, promedio).
- Materiales intuitivos: Lambertiano (rebote difuso aleatorio), metal (reflexión + fuzz),
  dieléctrico (refracción de Snell + aproximación de Fresnel de Schlick).
- Recursión con profundidad máxima; por qué el "cielo" actúa como fuente de luz.
- Figuras iniciales del proyecto: **esfera** y **plano** (plano infinito y quad finito).
- Desenfoque de profundidad de campo con lente delgada (versión intuitiva; la física llega en M7).
- Paralelización simple por filas/tiles (`std::thread` o `std::async`) y RNG por hilo con semilla.

**Bibliografía**
- *Ray Tracing in One Weekend* (Shirley et al.) — raytracing.github.io, **libro 1 completo**. Es la columna vertebral del módulo.
- *Ray Tracing: The Next Week* — solo los capítulos de quads y luces (el resto se usa en M4).
- Scratchapixel: "An Overview of the Ray-Tracing Rendering Technique".
- TU Wien Rendering Course (Károly Zsolnai-Fehér, YouTube) — primeras 5 lecciones: excelente intuición gratuita en video.

**Entregable**: reproducir la escena final del libro 1 de RTiOW (esferas aleatorias) + una escena propia
con plano y quads, invocable con `rayo render escena.json -o out.png --spp N --seed S` (parser mínimo,
se formaliza en M3).

**Checkpoint**
- [ ] Imagen final de RTiOW reproducida.
- [ ] Misma semilla + mismos parámetros ⇒ imagen idéntica bit a bit (invariante 5 de CLAUDE.md).
- [ ] Explicas la diferencia entre "el material dispersa el rayo" y "el material devuelve un color".

---

## M2 — PBR real: radiometría, Monte Carlo y path tracing

**Objetivo**: convertir el juguete de M1 en un renderer físicamente correcto. Este módulo es el corazón
teórico del proyecto: aquí vive la "P" de PBR.

**Temas**
- Radiometría: flujo (W), irradiancia (W/m²), **radiancia** (W/(sr·m²)), ángulo sólido; por qué la
  radiancia es la cantidad que viaja por un rayo.
- **La ecuación de render** (Kajiya 1986): `Lo = Le + ∫ f·Li·cosθ dω`. Leerla término a término hasta que sea obvia.
- BRDF/BSDF: definición formal, reciprocidad de Helmholtz, conservación de energía, linealidad.
- Integración Monte Carlo: estimador, insesgadez, varianza, convergencia O(1/√N); **importance sampling**.
- Muestreo del hemisferio: uniforme vs coseno-ponderado (y por qué el segundo reduce varianza para Lambert).
- Path tracing iterativo (loop, no recursión) con *throughput* y **ruleta rusa**.
- Luces de área emisivas y **Next Event Estimation** (muestreo directo de luces).
- **Multiple Importance Sampling** (Veach) — nivel introductorio: balance heuristic.
- Microfacetas: distribución de normales **GGX**, Fresnel (Schlick), sombreado geométrico de Smith;
  BRDF de **Cook–Torrance**; muestreo por importancia del NDF (nota sobre VNDF como mejora futura).
- Workflow metallic–roughness (compatible glTF) y el material "principled-lite" del proyecto (ADR-0007).
- Validación: **white furnace test** (entorno uniforme + albedo 1 ⇒ la imagen debe ser ≈ 1 en todas partes).

**Bibliografía**
- PBRT 4ª ed.: cap. 2 (Monte Carlo Integration), cap. 4 (Radiometry, Spectra, and Color — omite lo espectral),
  cap. 9 (Reflection Models), cap. 12 (Light Sources — luces de área), cap. 13 (Light Transport I).
- *Ray Tracing: The Rest of Your Life* (RTiOW libro 3) — **completo**: es el puente perfecto entre RTiOW y PBRT.
- Kajiya, *The Rendering Equation*, SIGGRAPH 1986 — el paper original, corto y legible.
- Walter et al., *Microfacet Models for Refraction through Rough Surfaces*, EGSR 2007 — donde nace GGX.
- Heitz, *Understanding the Masking-Shadowing Function in Microfacet-Based BRDFs*, JCGT 2014 — secciones 1–3.
- *Physically Based Rendering in Filament* (Google) — la mejor explicación aplicada y gratuita de BRDFs modernas.
- Boksánszky, *Crash Course in BRDF Implementation* — código de referencia limpio para verificar el tuyo.

**Entregable**: path tracer con Lambert + Cook–Torrance GGX + dieléctrico, NEE activable, Cornell Box
convergiendo, y suite de tests: reciprocidad de BSDF, white furnace (|E−1| < 1%), y comparación de
varianza con/sin NEE a spp fijo.

**Checkpoint**
- [ ] White furnace pasa para todos los materiales.
- [ ] NEE reduce el MSE de forma medible en la Cornell Box a 16 spp.
- [ ] Puedes explicar qué integra el estimador `f·Li·cosθ / pdf` y por qué dividir por la PDF.

---

## M3 — Arquitectura, formato de escena y CLI

**Objetivo**: pagar la deuda de diseño antes de crecer. Aquí el proyecto pasa de "script que renderiza"
a "sistema extensible". Con tu experiencia en Clean Architecture/DDD este módulo será rápido, pero no lo saltes:
gráfico ≠ backend web y hay decisiones propias del dominio.

**Temas**
- Puertos y adaptadores aplicados a render: `OfflineRenderer` vs `InteractiveRenderer` (ADR-0003).
- Factories con registro (`Registry<string, Creator>`) para shapes, materiales, integradores, cámaras y backends.
- Diseño del schema JSON de escena, versionado, validación con mensajes útiles (ruta JSON del error).
- Compilación de escena por backend (la escena de dominio nunca conoce Vulkan).
- CLI con subcomandos (CLI11), precedencia flags > escena > defaults, códigos de salida.
- Golden images: generación, almacenamiento, comparación perceptual (FLIP/SSIM), política de actualización.
- Logging estructurado y manejo de errores (`expected`-style para parsing; abort con contexto para bugs internos).

**Bibliografía**
- PBRT 4ª ed., cap. 1 "Introduction" — lee cómo pbrt organiza *su* sistema y compárala con la nuestra.
- *Clean Architecture* (Martin) — caps. de límites y plugins (repaso dirigido, ya lo conoces).
- *Game Engine Architecture* (Gregory), cap. de organización de subsistemas — perspectiva de industria.
- Los ADRs 0002–0006, 0011 y 0012 de este repo — son la especificación de este módulo.
- json-schema.org — referencia del schema.

**Entregable**: `rayo render/validate/info` operativos; añadir un material nuevo no toca el parser;
goldens automatizados en `tools/check.sh`.

**Checkpoint**
- [ ] `rayo validate` reporta errores con la ruta exacta del campo inválido.
- [ ] Registrar una figura nueva requiere tocar solo: su archivo, el registro, el schema y sus tests.
- [ ] Un cambio de golden requiere justificación escrita (política aplicada al menos una vez).

---

## M4 — Mallas de triángulos y aceleración (BVH)

**Objetivo**: pasar de figuras analíticas a **mallas** arbitrarias con rendimiento razonable.

**Temas**
- Representación de mallas: buffers de vértices/índices, atributos (posición, normal, UV).
- Intersección rayo–triángulo: algoritmo de **Möller–Trumbore**; coordenadas baricéntricas.
- Normales suaves por interpolación baricéntrica vs normales geométricas (y cuándo usar cada una).
- Carga de OBJ (tinyobjloader); triangulación; validación de mallas.
- **BVH**: construcción por mediana y por **SAH** (Surface Area Heuristic), aplanado a arreglo lineal,
  recorrido iterativo con stack propio (sin recursión — mismo layout servirá en GPU).
- Instancias: transformar el rayo al espacio objeto en vez de transformar la geometría (Transform por primitiva).
- Métricas: rayos/segundo, nodos visitados, profundidad del árbol.

**Bibliografía**
- PBRT 4ª ed., cap. 6 (Shapes — sección de triangle meshes) y cap. 7 (Primitives and Intersection Acceleration).
- Möller & Trumbore, *Fast, Minimum Storage Ray-Triangle Intersection*, JGT 1997.
- *Ray Tracing: The Next Week* — capítulo de BVH (versión pedagógica antes de la de PBRT).
- Wald, *On fast Construction of SAH-based Bounding Volume Hierarchies*, 2007 — opcional, para SAH binned.

**Entregable**: Stanford Bunny (~69k triángulos) renderizado con path tracing; benchmark documentado
BVH vs fuerza bruta (speedup esperado ≥ 100× en mallas medianas); `rayo bench` inicial.

**Checkpoint**
- [ ] Bunny converge en tiempo razonable a 64 spp con BVH.
- [ ] Tests de triángulo cubren bordes, rayos paralelos y backface.
- [ ] El recorrido del BVH es iterativo (listo para GPU).

---

## M5 — Vulkan compute: offline GPU

**Objetivo**: portar el path tracer a **compute shaders**. Es el módulo con más fricción de API: la
recompensa es que M6 reutiliza el 70% de esta infraestructura.

**Temas**
- Arquitectura de Vulkan: instance, physical/logical device, queues, extensiones; validation layers.
- Memoria: heaps y tipos, **VMA**, staging buffers, transferencias.
- Recursos: SSBOs para escena/BVH aplanados, storage image para acumulación, descriptor sets/layouts.
- Compute pipeline: shader GLSL → SPIR-V, push constants, dispatch, workgroups.
- Sincronización: barriers de memoria/imagen, fences, timeline semaphores (lo mínimo necesario).
- PRNG en GPU (PCG) con streams por píxel + semilla global.
- Portar el kernel: escena aplanada (arrays de primitivas, nodos BVH lineales de M4), path tracing
  **megakernel** (un dispatch por pasada de acumulación) — wavefront queda como lectura, no como meta.
- Acumulación multi-dispatch, readback y escritura de PNG; timestamps de GPU para medir.
- Duplicación controlada C++/GLSL: mismos nombres, constantes compartidas por header generado,
  y **tests de paridad** CPU↔GPU como red de seguridad (ADR-0012).

**Bibliografía**
- vulkan-tutorial.com — hasta compute shaders inclusive (la base).
- vkguide.dev — inicialización moderna, bootstrapping, VMA en práctica.
- Khronos *Vulkan Guide* (github.com/KhronosGroup/Vulkan-Guide) — el mapa mental de la API.
- Sascha Willems, *Vulkan Examples* — ejemplo `computeraytracing` como referencia viva.
- VMA (GPUOpen) — documentación oficial.
- PBRT 4ª ed., cap. 15 (Wavefront Rendering on GPUs) — **solo lectura**, para entender por qué existe
  wavefront y qué sacrifica el megakernel.

**Entregable**: backend `vk-compute` que renderiza las escenas golden con paridad visual respecto a CPU
(FLIP medio bajo el umbral de ADR-0012), speedup medido y documentado, validation layers limpias.

**Checkpoint**
- [ ] `rayo render escena.json --backend vk-compute` produce imagen equivalente a CPU.
- [ ] Cero errores/warnings de validation layers.
- [ ] Sabes explicar qué hace un barrier y por qué tu dispatch lo necesita.

---

## M6 — Tiempo real: `rayo view`

**Objetivo**: ventana interactiva con cámara libre y acumulación progresiva; el "render desde el coche"
en vivo se vuelve posible aquí.

**Temas**
- Swapchain, presentación, frames in flight; loop interactivo con timing (`ms/frame`).
- Input (GLFW): cámara orbital y fly; reset de acumulación al mover; convergencia al soltar.
- **Aceleración por hardware**: `VK_KHR_acceleration_structure` (BLAS por malla, TLAS con instancias) +
  **`VK_KHR_ray_query` desde compute** — ruta principal (reutiliza M5; sin Shader Binding Table).
- Extensión opcional: ray tracing pipeline completo (`VK_KHR_ray_tracing_pipeline`, SBT, raygen/miss/chit).
- Fallback: si el hardware no soporta RT, `vk-compute` con BVH por software sigue sirviendo el modo view (más lento).
- Tone mapping en el shader de presentación (exposición + ACES aproximado — se formaliza en M7).
- Overlay con Dear ImGui: spp acumulados, ms/frame, controles de cámara/exposición.
- Nociones de denoising temporal (acumulación) — SVGF/OIDN quedan como trabajo futuro.

**Bibliografía**
- nvpro-samples, *vk_raytracing_tutorial_KHR* — el tutorial de referencia (incluye variante ray query).
- *Ray Tracing Gems* I y II (NVIDIA/Apress, **gratis**) — Gems I caps. 2–3 y 16; Gems II según necesidad.
- *Real-Time Rendering*, 4ª ed. (Akenine-Möller et al.), cap. 26 "Real-Time Ray Tracing".
- vkguide.dev — swapchain y loop.
- Khronos ray tracing samples y best practices.

**Entregable**: `rayo view escena.json --backend vk-rt` con cámara interactiva, acumulación progresiva,
overlay ImGui y hot-reload de la escena (recargar JSON con una tecla).

**Checkpoint**
- [ ] Escena simple interactiva a >30 fps en tu GPU; converge al mismo resultado que el modo offline.
- [ ] BLAS/TLAS se reconstruyen correctamente al recargar la escena.
- [ ] El toggle foto/interactivo es solo elegir subcomando y backend (sin código especial por escena).

---

## M7 — Parametrización física

**Objetivo**: la capa opt-in que convierte parámetros del mundo real en parámetros de render (ADR-0010).
Caso guía: **cámara montada en un coche en movimiento**, en foto y en tiempo real.

**Temas**
- Cámara física: tamaño de sensor (36×24 mm por defecto), distancia focal → FOV
  (`fov_y = 2·atan(h_sensor / 2f)`), número f → radio de apertura (`f / 2N`), distancia de enfoque.
- Exposición: tríada ISO/shutter/apertura, EV100, y el mapeo exposición → escala de radiancia
  (modelo de Frostbite); auto-exposición por promedio de log-luminancia en modo interactivo.
- Tone mapping: por qué es necesario, curva ACES aproximada (fit de Narkowicz/Hill).
- **Motion blur físico**: tiempo por rayo muestreado en `[apertura, cierre]` del shutter; interpolación
  de transformaciones de objetos y de la pose de cámara.
- Unidades fotométricas de luces (lúmenes/candelas → radiancia) — opcional.
- **Rig vehicular**: trayectoria muestreada (CSV: `t, x, y, z [, heading]`) → spline Catmull-Rom → `pose(t)`;
  montaje con offset; en offline produce motion blur real, en interactivo mueve la cámara "a bordo".
  La trayectoria puede venir de telemetría real GPS/IMU (p. ej., un tracker ESP32), lo que conecta
  directamente con tu stack de GoalTime.

**Bibliografía**
- PBRT 4ª ed., cap. 5 (Cameras and Film) — el capítulo central del módulo.
- Kolb, Mitchell & Hanrahan, *A Realistic Camera Model for Computer Graphics*, SIGGRAPH 1995.
- Lagarde & de Rousiers, *Moving Frostbite to Physically Based Rendering 3.0* — secciones de exposición
  y unidades de luz: la referencia práctica definitiva.
- Filament docs — sección "Physical light units".
- Narkowicz, *ACES Filmic Tone Mapping Curve* (blog) — el fit que implementarás.

**Entregable**: escena `car-cam.json` con bloque `physics` activado:
(a) `rayo render` produce una foto con motion blur creíble a 60 km/h y shutter 1/50;
(b) `rayo view` recorre la trayectoria con exposición ajustable/automática;
(c) misma escena sin bloque `physics` sigue renderizando con la cámara simple.

**Checkpoint**
- [ ] Cambiar f-number/ISO/shutter altera la imagen de forma físicamente coherente.
- [ ] El motion blur desaparece al fijar shutter → 0 (caso límite correcto).
- [ ] La trayectoria acepta un CSV de telemetría real sin tocar código.

---

## Después de M7 (backlog de crecimiento)

Texturas e IBL (environment maps con importance sampling) · glTF completo · VNDF sampling ·
wavefront GPU (PBRT c.15) · denoising (OIDN) · volúmenes (PBRT c.11/14) · render espectral ·
Slang como lenguaje único CPU/GPU (candidato a ADR). Cada uno merece su propio ADR al llegar.
