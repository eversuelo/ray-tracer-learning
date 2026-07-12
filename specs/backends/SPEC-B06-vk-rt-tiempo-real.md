# SPEC-B06 — Backend vk-rt: tiempo real con ray queries (rayo view)

## Meta

- **ID**: SPEC-B06 · **Ola**: 4 · **Fase roadmap**: F6
- **Dependencias**: B03 (vk_common), B01 (settings/semillas) · B04 NO es prerequisito (comparten GLSL util, no pipeline) · **Bloquea**: I01, I02
- **ADRs relevantes**: 0002, 0003, 0004 · **ADR nuevo: SÍ** (ray query vs RT pipeline; geometría procedural vs teselada)
- **Toca código**: SÍ (`src/backends/vk_rt/`, `cli`) · **Rama sugerida**: `feat/b06-vk-rt` · **Tamaño**: muy grande (2–3 sesiones)
- **Gate de entorno**: el de B03 **más** extensiones RT: `VK_KHR_acceleration_structure`,
  `VK_KHR_ray_query` (verifica con `vulkaninfo | grep -i "ray_query\|acceleration"`). GLFW y
  Dear ImGui entran aquí (FetchContent).

## Objetivo

Implementar `rayo view escena.json --backend vk-rt`: ventana interactiva con path tracing por
**ray queries** sobre BLAS/TLAS y **acumulación progresiva** — la imagen parte ruidosa y converge
mientras la cámara no se mueva; al moverla, se resetea. Es el tercer backend del diseño (puerto
`InteractiveRenderer` de docs/02: el backend posee el loop).

## Requisitos

### Decisión previa (ADR obligatorio ANTES de codificar — plantilla en docs/03 §decisiones)

1. **Ray query en compute** (recomendado por simplicidad: reusa el estilo megakernel de B04, sin
   SBT) vs ray tracing pipeline completo. Documenta pros/contras y decide.
2. **Geometría**: las primitivas son esferas y quads:
   - Quads → 2 triángulos por quad en la BLAS (exacto, trivial).
   - Esferas → geometría **procedural** (`VK_GEOMETRY_TYPE_AABBS_KHR` + test de intersección
     manual en el shader al iterar candidatos del ray query) — recomendado; la alternativa
     (teselar icosferas) introduce error geométrico visible en siluetas/refracción. Decide y al ADR.

### Compilación de escena (ADR-0003)

- `vk_rt::compile(Scene)` → BLAS por tipo de geometría + TLAS con instancias; buffers de
  materiales/luces como en B04 (comparte structs y GLSL de utilidades con B04 vía include común
  si existe — no dupliques por tercera vez lo duplicable).

### Loop interactivo (puerto `InteractiveRenderer::run(Scene, ViewSettings)`)

- Swapchain GLFW; imagen de acumulación float (storage image); cada frame añade 1+ spp y
  presenta `acc/N` tonemapeado (sRGB solo al presentar — invariante 6).
- **Reset de acumulación** cuando cambia la cámara (I01 trae los controles; aquí basta una
  cámara orbital mínima con mouse para poder verificar el reset).
- Overlay ImGui mínimo: ms/frame, FPS, spp acumulado, nombre del backend/GPU.
- Cierre limpio (validation layers en silencio al salir).

### CLI

- `rayo view <escena> [--backend vk-rt]` (único backend interactivo por ahora); `rayo view` con
  backend no interactivo o sin soporte RT → error legible con sugerencia.

## Restricciones

- Invariantes 1, 3, 6, 7 (el Y-flip se absorbe aquí/vk_common, jamás en core).
- El viewer NO escribe archivos de imagen en esta spec (la captura llega en I01, delegando en
  `core::Film`).
- La acumulación es el "denoiser" de esta etapa (FAQ de docs/03): no metas SVGF/OIDN.

## Entregables

1. `src/backends/vk_rt/` completo + shaders + registro CLI.
2. ADR de la decisión ray query/geometría (escrito y aceptado antes del grueso del código).
3. Reporte con: GPU usada, FPS en cornell-canonica y campo-esferas a 1280×720, evidencia del
   reset de acumulación (dos capturas de pantalla del SO o descripción reproducible).

## Aceptación y verificación

1. `rayo view scenes/cornell-canonica.json --backend vk-rt` abre ventana; la imagen converge
   visiblemente en < 5 s quieta (misma iluminación que el render offline — validación visual
   contra `renders/cornell-canonica.png`).
2. Mover la cámara resetea la acumulación (ruido fresco) y NO deja ghosting.
3. `scenes/campo-esferas.json` (468 objetos) mantiene ≥ 30 FPS a 720p en una GPU con RT por
   hardware (si tu GPU no llega, reporta el número — el umbral es meta, no gate duro; lo que sí
   es gate: sin crashes ni validation errors).
4. Las esferas se ven redondas en silueta y refracción (si elegiste procedural, esto valida tu
   intersector GLSL; comparar de cerca contra el render offline de E05).
5. Cerrar la ventana termina el proceso limpio (exit 0, validation layers sin quejas).

## Persistencia

- ADR obligatorio (ítem 2). AITL: decisión + FPS medidos. CLAUDE.md: comandos de `view` y estado F6.
