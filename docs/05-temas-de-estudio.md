# Temas de estudio — del bootstrap al path tracer con NEE + MIS

> Ruta de repaso para dominar la teoría detrás del estado actual del proyecto (F2/F3).
> Cada bloque indica **qué dominar**, **dónde nos mordió en este repo** (bugs reales de la
> auditoría 2026-07-11, ver ADR-0016) y **referencias**. Marca cada tema al repasarlo.
>
> Referencias abreviadas: **PBRT** = *Physically Based Rendering* 4ª ed. (pbr-book.org) ·
> **RTIOW-1/2/3** = serie *Ray Tracing in One Weekend* (Shirley) · **Veach** = tesis de
> Eric Veach, *Robust Monte Carlo Methods for Light Transport Simulation* (Stanford, 1997).

## Bloque 0 — Fundamentos matemáticos y geométricos

- [ ] **Álgebra vectorial aplicada**: producto punto (proyección, coseno entre direcciones),
  producto cruz (normales, orientación, área del paralelogramo), normalización y sus costos.
  *En el repo*: `math.hpp`; el `Quad` usa `‖u×v‖` como área y `w = n/(n·n)` para coordenadas planares.
- [ ] **Intersección rayo-esfera** (forma cuadrática, discriminante, elección de raíz) e
  **intersección rayo-plano/quad** (coordenadas α,β en la base del paralelogramo).
  *En el repo*: `sphere.hpp`, `quad.hpp`.
- [ ] **Normales orientadas y `front_face`**: por qué se distingue la cara de llegada del rayo.
  *Dónde nos mordió*: la luz emitía por ambas caras porque `emitted()` ignoraba `front_face`;
  el NEE contra la cara trasera (a 1 unidad del techo) divergía como 1/d² y llenaba TODA la
  imagen de fireflies. Fix en ADR-0016.
- [ ] Referencias: RTIOW-1 caps. 4-6; PBRT cap. 3 (geometría) y 6 (formas).

## Bloque 1 — Radiometría y la ecuación de renderizado

- [ ] **Magnitudes radiométricas**: flujo, irradiancia, intensidad y **radiancia** (por qué la
  radiancia es la cantidad que viaja por un rayo y se conserva en el vacío).
- [ ] **Ángulo sólido** (estereorradianes) e integración sobre el hemisferio.
- [ ] **La ecuación de renderizado (Kajiya 1986)**:
  `Lo(x,ωo) = Le(x,ωo) + ∫ f(x,ωi,ωo) · Li(x,ωi) · |cosθi| dωi`
  — memorízala término a término.
  *Dónde nos mordió*: el integrador omitía el `|cosθi|` ⇒ estimaba la integral equivocada:
  sesgo de **2× por rebote difuso** (verificado con white furnace: daba 2a en vez de a, y
  empíricamente 0.478 vs 0.254 de luminancia media) más fireflies en direcciones rasantes
  (división por pdf ∝ cosθ sin el cosθ compensante en el numerador).
- [ ] **BRDF y sus propiedades**: reciprocidad de Helmholtz, conservación de energía,
  BRDF lambertiana = albedo/π (deducir el π del white furnace).
- [ ] **White furnace test** como herramienta: entorno constante L=1 ⇒ esfera convexa
  lambertiana debe salir exactamente `a·L`. *En el repo*: `tests/unit/test_integrator.cpp`.
- [ ] Referencias: PBRT cap. 4 (radiometría); RTIOW-3 caps. 1-5.

## Bloque 2 — Integración Monte Carlo

- [ ] **El estimador MC básico**: `F ≈ (1/N) Σ f(Xi)/p(Xi)`; insesgadez, varianza,
  consistencia, y la convergencia O(1/√N) (por qué duplicar spp solo reduce el ruido √2).
- [ ] **Importance sampling**: la varianza cae cuando p(x) ∝ f(x); caso perfecto = varianza cero.
  *En el repo*: muestreo coseno de `Lambertian::scatter` ⇒ `f·cos/pdf = albedo` constante
  (test "f·cos/pdf == albedo").
- [ ] **Cambio de variable y Jacobianos**: convertir una pdf por unidad de **área** en la luz a
  pdf por **ángulo sólido**: `p_ω = p_A · d² / |cosθ_luz|`. Deducirlo, no memorizarlo.
  *En el repo*: `Quad::pdf()`; test "Jacobiano área→ángulo sólido" (compara contra fuerza bruta).
- [ ] **Estratificación y secuencias de baja discrepancia** (jitter, Sobol, PCG) — pendiente F4.
- [ ] Referencias: PBRT caps. 2 y A (muestreo); Veach cap. 2.

## Bloque 3 — Algoritmos de transporte de luz

- [ ] **Path tracing**: formulación recursiva vs **iterativa con throughput acumulado**
  (`β = Π f·cos/pdf`). La iterativa es la que se traduce a GPU (sin pila de recursión) y la
  que permite Ruleta Rusa correcta. *En el repo*: `Camera::ray_color` (ADR-0016).
- [ ] **Next Event Estimation (NEE)**: muestrear la luz explícitamente con shadow ray de
  visibilidad en cada rebote difuso. Por qué reduce varianza: separa la integral en
  directa+indirecta y la directa se resuelve con una muestra dirigida.
- [ ] **Multiple Importance Sampling (Veach)**: el problema del doble conteo, pesos con
  **balance heuristic** vs **power heuristic** (β=2), y el estimador de dos muestras vs el
  de una muestra (mixture). *Dónde nos mordió*: el mixture 50/50 original tenía más varianza
  y, con la lista de luces vacía, un sesgo 2× (denominador 0.5·p_bsdf con dirección BSDF pura).
  Verifica: `w_f + w_g = 1` (partición de la unidad, test en el repo).
- [ ] **Ruleta Rusa insesgada**: terminar caminos con probabilidad q y compensar dividiendo por
  la probabilidad de supervivencia. Estilo PBRT: solo aplicarla cuando `max(β) < 1` (no inflar
  caminos brillantes) y desde el rebote ~4. *Dónde nos mordió*: la versión previa usaba el
  albedo local (mataba 55% por rebote en la pared verde) y la primera corrección con clamp
  [0.05, 0.95] inflaba las cadenas de cristal (1/0.95 por rebote).
- [ ] **Materiales delta (especulares)**: por qué un espejo/dieléctrico tiene pdf = δ y NEE es
  imposible ahí; el peso MIS de la emisión tras un rebote delta es 1.
- [ ] **Cáusticas y caminos S(D)S**: por qué el path tracing unidireccional las resuelve mal
  (probabilidad minúscula de conectar luz↔ojo a través de especulares); panorama de
  soluciones: BDPT, Metropolis (MLT), photon mapping/SPPM, denoisers (OIDN/SVGF) — y por qué
  para este proyecto educativo basta clamp + spp (fuera de alcance según CLAUDE.md).
- [ ] Referencias: RTIOW-3 completo; PBRT caps. 13-14; Veach caps. 9-10 (MIS).

## Bloque 4 — Materiales físicamente basados

- [ ] **Lambertiano**: deducción del π, muestreo coseno vía `normal + esfera unitaria`.
- [ ] **Reflexión especular** y metal con `fuzz` (y su límite: con fuzz>0 ya no es delta —
  deuda técnica actual: se trata como delta porque `pdf()==0` hereda de la base).
- [ ] **Dieléctricos**: ley de Snell, reflexión interna total, **Fresnel** y la aproximación de
  **Schlick**; por qué la atenuación es (1,1,1) y el Fresnel se resuelve estocásticamente
  (la probabilidad de elegir reflexión ES el peso de Fresnel ⇒ f/pdf se cancela).
- [ ] **Luces de área unidireccionales**: emisión solo por la cara frontal (`front_face`).
- [ ] Siguiente nivel (F5+): microfacetas (GGX), conductores con Fresnel complejo, energía
  en rough dielectrics. Referencias: PBRT caps. 8-9; RTIOW-1 caps. 9-11.

## Bloque 5 — Arquitectura e ingeniería del renderer

- [ ] **Puertos y adaptadores**: el core de dominio sin I/O ni GPU (invariante 1); por qué
  `film.cpp` incluyendo stb es una violación pendiente de sanear.
- [ ] **Factories y registro** (invariante 2): eliminar los `if/else` por tipo del parser.
- [ ] **Reproducibilidad**: RNG con semilla explícita por píxel/muestra (invariante 5 — roto
  hoy: `mt19937` static sin semilla, además no thread-safe ⇒ bloquea el multihilo).
- [ ] **TDD para renderers**: furnace, reciprocidad, normalización de pdf, consistencia
  sample/pdf, imágenes golden con comparador perceptual (FLIP/SSIM).
- [ ] **Metodología de diagnóstico de ruido**: instrumentar el integrador (log de
  contribuciones grandes por mecanismo), experimentos de ablación (apagar RR, sustituir
  materiales), métricas objetivas (fireflies vs mediana 3×3, σ en parches planos).
  Así se encontró el bug de la emisión bidireccional.
- [ ] Referencias: PBRT cap. 1 (arquitectura); docs/02-arquitectura.md; ADR-0016.

## Bloque 6 — Lo que viene (F4-F6): estudiar antes de implementar

- [ ] **BVH**: construcción por mediana/SAH, recorrido iterativo, AABB slab test.
  (PBRT cap. 7; RTIOW-2 cap. 3).
- [ ] **Mallas**: OBJ/tinyobjloader, test de Möller–Trumbore para triángulos, normales suaves.
- [ ] **Samplers**: PCG32, estratificación, Sobol/Owen (PBRT cap. 8 4ª ed.).
- [ ] **Paralelismo CPU**: render por tiles, RNG por tile/píxel, falso compartir en el Film.
- [ ] **GPU (Vulkan)**: compute megakernel vs wavefront; por qué el integrador iterativo con
  throughput es el prerrequisito; BLAS/TLAS y ray queries para tiempo real.

---

### Mapa bug → tema (para la bitácora de la tesis)

| Bug encontrado (auditoría 2026-07-11) | Tema que lo previene |
|---|---|
| Coseno faltante en el estimador (sesgo 2× + fireflies en penumbra) | Bloque 1: ecuación de render término a término; white furnace |
| Emisión bidireccional → NEE 1/d² contra cara trasera | Bloque 0: `front_face`; Bloque 3: NEE |
| Mixture 50/50 con sesgo 2× sin luces | Bloque 3: MIS de dos muestras y pesos |
| RR sobre albedo local matando 55% de caminos | Bloque 3: RR sobre throughput acumulado |
| RR con clamp que inflaba cadenas especulares | Bloque 3: RR estilo PBRT (solo β<1) |
| `mt19937` sin semilla (irreproducible, no paralelizable) | Bloque 5: reproducibilidad |
