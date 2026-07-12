# Historia y evolución del proyecto "Rayo"

Cronología de cómo nació y creció este ray tracer, reconstruida desde dos fuentes primarias:
el ledger de ADRs (`docs/adr/`, espejado en la memoria durable AITL del proyecto
`ray-tracer-learning`) y las memorias de sesión registradas en AITL al cierre de cada tarea.
Cada etapa cita las decisiones (ADR) y especificaciones (SPEC) que la gobernaron.

## Génesis (2026-07-11): los cimientos en un día

El proyecto nació con una ráfaga de 13 decisiones fundacionales tomadas y documentadas el
mismo día (ADR-0001 … ADR-0013, hoy todas *Aceptadas*):

- **ADR-0001 — C++20** como lenguaje y estándar, con build por CMake ≥ 3.26 + presets
  (y una realidad incómoda que marcó todo lo que siguió: la máquina de desarrollo no tenía
  cmake/ninja, así que el proyecto vivió meses con una línea de `g++` manual documentada).
- **ADR-0002 — Arquitectura de puertos y adaptadores**: un solo núcleo de dominio
  (`core`) y N backends que lo *compilan* a su representación (CPU con punteros+BVH,
  Vulkan compute con buffers planos, Vulkan RT con BLAS/TLAS). Esta decisión temprana es
  la columna vertebral de todo el repo; los invariantes 1–8 de `CLAUDE.md` derivan de aquí.
- **ADR-0003 — Librería matemática propia** (`rt::math` header-only): Vec3/Ray/Interval/Aabb
  sin dependencias, con las convenciones fijadas de una vez (mano derecha, +Y arriba,
  cámara mira −Z, radiancia lineal).
- **ADR-0004/0005 — Esfera como primitiva base y abstracción `Hittable`**: el patrón
  RTiOW (*Ray Tracing in One Weekend*) como punto de partida pedagógico.
- **ADR-0006/0007 — Interfaz de materiales dispersores** y los tres materiales PBR básicos
  (Lambert, metal con fuzz, dieléctrico con Schlick).
- **ADR-0008/0009 — Cámara con antialiasing por jitter y profundidad de campo** (lente delgada).
- **ADR-0010/0011/0012 — Film + salida de imagen, CLI con CLI11, y parsing declarativo
  de escenas JSON** — la tríada que convirtió un programa de juguete en una herramienta:
  desde entonces toda escena es un JSON versionable y todo render es un comando reproducible.
- **ADR-0013 — Iluminación directa con luces de área** (quads muestreables): el primer paso
  más allá del path tracing ingenuo.

## La búsqueda del integrador correcto (ADR-0014 → 0015 → 0016)

La historia más instructiva del ledger es la del integrador, porque muestra el mecanismo de
evolución del proyecto (invariante 8: una decisión solo se cambia con un ADR que la supersede):

1. **ADR-0014** introdujo NEE + MIS (Next Event Estimation con Multiple Importance Sampling).
2. **ADR-0015** añadió ruleta rusa para terminar caminos.
3. **ADR-0016** los **supersedió a ambos**: la implementación recursiva se reemplazó por un
   integrador **iterativo** con MIS de dos muestras (power heuristic β=2), emisión
   unidireccional (una luz solo emite por su cara frontal — sin esto, NEE contra la cara
   trasera de una luz pegada a una superficie diverge como 1/d²) y ruleta rusa sobre el
   *throughput* acumulado estilo PBRT (solo mata caminos ya atenuados, sin sesgo).

ADR-0014 y 0015 siguen en el ledger con estado *Superseded* — la motivación sobrevive, la
implementación no. Ese es el patrón que el proyecto usa para no reescribir su historia.

## La suite de specs y la orquestación multi-agente (2026-07-11)

Con el núcleo estable, el trabajo se organizó en una **suite de 14 especificaciones**
autocontenidas (`specs/`): escenas E01–E06, backends B01–B06, interactivas I01–I02 — cada una
con datos exactos, criterios de aceptación ejecutables y reglas para agentes implementadores.
Cada composición de escena se verificó **renderizando un borrador antes de congelar los
números** en la spec; ese proceso destapó los dos primeros bugs históricos: `Sphere` clampeaba
el radio negativo a 0 (el truco RTOW de la esfera hueca era un no-op silencioso) y
`three-spheres.json` renderizaba negro absoluto (sin `background` ni luces).

La ejecución fue una **orquestación multi-agente registrada en AITL**: un coordinador con
subagentes paralelos, uno por spec, con verificación independiente de cada entregable
(el orquestador re-validaba renders y métricas; no confiaba en los reportes). De esa sesión
quedaron en la memoria del proyecto lecciones de proceso que siguen vigentes: los claims de
tareas (`claim_task`) nacieron después de que dos sesiones concurrentes chocaran trabajando
el mismo repo sin coordinación, y el commit lo hace el dueño del repo, nunca los agentes.

**Ola 1 — E01–E06** (todas *Aceptadas* en el ledger AITL): Cornell canónica con cajas
rotadas calculadas a mano, barrido diagnóstico de materiales 3×5, luminarias de igual
potencia (validación de NEE+MIS), esfera hueca de vidrio (que además **reparó**
`three-spheres` con la burbuja funcional: radio positivo + ior invertido 1/1.5), showcase
con DoF (candidata a portada) y el campo de esferas — cuyo render de **142.99 s** a
800×450/100spp con intersector lineal single-thread quedó registrado como el *baseline*
oficial del benchmark.

**Ola 2 — SPEC-B01, "deuda del núcleo" (ADR-0017)**: el RNG global sin semilla se reemplazó
por **PCG32 con semilla explícita y un stream por píxel** — desde entonces mismo
`(escena, semilla, spp)` ⇒ imagen byte-idéntica, con 1 o con N hilos. Nacieron las
**factories** de figuras y materiales (el parser dejó de ramificar por tipo — invariante 2),
stb salió de `core` a `src/io` (invariante 1), se levantó el clamp del radio negativo y las
esferas emisivas entraron al NEE con muestreo de cono. Verificación: no-regresión de
luminancia sobre las 7 escenas del corpus.

**Ola 3 — SPEC-B02, BVH + backend CPU formal (ADR-0018)**: BVH por mediana con recorrido
iterativo, el integrador extraído de `Camera` a `core/integrator.hpp`, y el backend CPU
formal multihilo por tiles. El benchmark contra el baseline de E06: **142.99 s → 14.04 s
con BVH 1-hilo (10.2×) → 4.3 s con 20 hilos (~33×)**, con render byte-idéntico entre 1 y
N hilos. Ese mismo día, como trabajo ad-hoc, llegó el **toro analítico** (cuártica resuelta
con Ferrari/Cardano + refinado por Newton).

Las specs B03–B06 e I01–I02 (todo lo GPU) quedaron **bloqueadas por gate de entorno**:
sin cmake, sin ninja, sin glslc, sin Vulkan SDK en la máquina.

## Mallas y mundo real (2026-07-12, SPEC-M01 / ADR-0019)

La segunda mitad de F4: **mallas trianguladas** con el patrón pbrt §6.5 (`TriangleMesh`
posee los buffers; cada `Triangle` referencia índices), intersección Möller–Trumbore,
normales de shading interpoladas, y un **loader OBJ propio** en `scene_io` (la máquina no
tenía red para FetchContent cuando se especificó; cuando se implementó ya la tenía, pero el
loader propio se mantuvo por control). Dos decisiones finas que quedaron en el ADR: el
épsilon del determinante es 1e-8 (el 1e-4 sugerido en la spec agujereaba mallas con aristas
pequeñas) y **cada malla se compila a su propio BVH anidado** en el BVH del mundo — no
existe camino de código sin aceleración. Los assets de estudio (shader ball ~21k triángulos
y ciclorama) se generan proceduralmente con Python puro.

El mismo día llegó el salto al **mundo real**: conversor glTF/GLB→OBJ (con el hallazgo de
que los GLB con Draco requieren descompresión previa), **texturas de imagen** (`ImageTexture`
sRGB→lineal bilineal + material `textured` con lector PPM propio; `Material::eval` pasó a
recibir el `HitRecord` completo para evaluar albedo en UV — cambio verificado byte-idéntico
sobre el corpus), separación de vértices en seams de atlas, y un pipeline completo
GLB-multimaterial→escena (`tools/gltf2scene.py`). Resultados visibles en la galería del
README: el carrito (141k tris, con split geométrico en carrocería/vidrios/ruedas), el
guardián qilin (escaneo de 677k tris con textura fotográfica) y la villa costera
(948k tris, 63 materiales).

## La réplica del curso (SPEC-R00–R05, ADR-0020/0021)

Para la comparativa de la tesis, el motor recreó los renders de referencia del curso
IA7200-L (los "objective" del experimento):

- **ADR-0020 — Integradores seleccionables**: `IntegratorFactory` (invariante 2 otra vez)
  con `path-mis` (default, byte-idéntico al anterior), los tres estimadores didácticos de
  iluminación directa (hemisferio 1/2π, esfera 1/4π, coseno cosθ/π), muestreo de fuente
  de área, AOVs de distancia/normal, y luz puntual delta en NEE.
- **ADR-0021 — Conductor complejo**: microfacets **Beckmann** + Smith G1 + **Fresnel
  conductor exacto por canal (η + iκ)** con muestreo de importancia de la distribución —
  deliberadamente distinto del GGX+VNDF de SPEC-M02 (pendiente), porque replica la física
  exacta del material del curso.

La recreación del render final (path tracing + MIS β=2, 1024×768 @ 32 spp) quedó a
**RMS ≈ 5.2%** del original; la diferencia dominante es tone mapping (gamma 2.0 vs 2.2) y el
propio ruido MC. Dos hallazgos para la tesis: el preset "oro" del curso produce F(0°) ≈ 0.92
en los tres canales (se ve plateado — verificado contra la fórmula analítica, no es bug), y
a igual spp nuestro render tiene visiblemente menos varianza que el original — atribuible al
RNG (PCG32 por píxel vs `rand()` global) y a la ruleta rusa sobre throughput.

## Vulkan: el repo hermano (SPEC-B03/B06 → `../rayo-vk`)

Las specs GPU pasaron meses bloqueadas por el gate de entorno. El desbloqueo se decidió en
dos movimientos: instalar el toolchain (pendiente al escribir esto) y crear el **repo hermano
`rayo-vk`** — CLI independiente (`rayo-vk`) que comparte el contrato de escenas JSON y se
coordina vía AITL, con `vk_common` (VulkanContext 1.3, upload por staging, regla glslc),
smoke test de aceptación, y el visor interactivo `rayo-vk view`: ray queries en compute
sobre BLAS/TLAS, acumulación progresiva y **cámara orbital con límites duros** definidos por
el bloque `view` de cada escena. Todo el C++ está verificado con `-Werror` contra los
headers pineados; la aceptación formal (smoke en GPU real, RTX 4050) espera al toolchain.

## Las constantes de la evolución

Mirando el ledger completo (ADR-0001…0021 + 20 specs), los patrones que se repiten:

1. **Ninguna decisión se pierde**: se supersede con otra ADR (0014/0015 → 0016) o se paga
   como deuda explícita con spec propia (B01). El ledger es append-only.
2. **Verificación independiente**: cada spec cerró con criterios ejecutables, y la
   orquestación re-verificó los entregables de cada agente. El corpus byte-idéntico
   (md5 del render determinista) se convirtió en el detector de regresiones estándar.
3. **La reproducibilidad fue una inversión temprana que pagó todo lo demás**: sin la semilla
   por píxel de B01 no habría corpus byte-idéntico, ni benchmark limpio de B02, ni la
   verificación de que las texturas no alteraron el integrador.
4. **El entorno también es historia**: medio roadmap (todo lo GPU) vivió bloqueado por un
   gate de toolchain, y el proyecto avanzó *alrededor* del bloqueo (mallas, texturas,
   réplica) en vez de esperarlo.

## Línea de tiempo compacta

| Fecha | Hito | Evidencia |
|---|---|---|
| 2026-07-11 | Fundación: 13 ADRs (C++20, puertos/adaptadores, math propia, RTiOW, film/CLI/JSON) | ADR-0001…0013 |
| 2026-07-11 | Integrador definitivo: iterativo, MIS β=2, emisión unidireccional, RR sobre throughput | ADR-0016 (supersede 0014/0015) |
| 2026-07-11 | Suite de 14 specs + orquestación multi-agente; Ola 1 (E01–E06) completa | SPEC-E01…E06 aceptadas; baseline 142.99 s |
| 2026-07-11/12 | Deuda del núcleo: PCG32 por píxel, factories, esferas emisivas en NEE | ADR-0017, SPEC-B01 |
| 2026-07-11 | BVH + backend CPU multihilo: 10.2× / ~33× sobre el baseline; toro analítico ad-hoc | ADR-0018, SPEC-B02 |
| 2026-07-12 | Mallas trianguladas + loader OBJ + shader ball/ciclorama procedurales | ADR-0019, SPEC-M01 |
| 2026-07-12 | Texturas de imagen, pipeline glTF (carrito, qilin, villa), CLI ergonómica | memorias AITL (ad-hoc) |
| 2026-07-12 | Réplica objective P1–P5: integradores seleccionables + conductor η/κ; RMS 5.2% vs referencia | ADR-0020/0021, SPEC-R00…R05 |
| 2026-07-12 | Repo hermano `rayo-vk`: vk_common + visor interactivo con límites de cámara (pendiente de gate) | SPEC-B03/B06, repo `../rayo-vk` |
