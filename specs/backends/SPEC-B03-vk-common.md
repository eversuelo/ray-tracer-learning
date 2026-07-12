# SPEC-B03 — vk_common: contexto Vulkan compartido

## Meta

- **ID**: SPEC-B03 · **Ola**: 2 · **Fase roadmap**: F5 (infraestructura previa)
- **Dependencias**: ninguna de código · **GATE DE ENTORNO** (ver abajo) · **Bloquea**: B04, B06
- **ADRs relevantes**: 0002 (backends), 0004 (Vulkan como única API GPU) · **ADR nuevo: NO** (ya decidido en 0004), salvo desviaciones
- **Toca código**: SÍ (`src/backends/vk_common/`, CMake) · **Rama sugerida**: `feat/b03-vk-common` · **Tamaño**: medio-grande (1 sesión)
- Lee primero `specs/README.md` y `docs/02-arquitectura.md` (fila `backends/vk_common` de la tabla de responsabilidades).

## GATE DE ENTORNO — verificar ANTES de empezar

Esta spec requiere lo que la máquina de referencia HOY NO tiene:

```bash
cmake --version   # ≥ 3.26
ninja --version
glslc --version   # shaderc (Vulkan SDK)
vulkaninfo --summary | head -30   # driver con Vulkan >= 1.3
```

Si algo falta, **detente y repórtalo** (regla 8 del README de specs). No intentes emular ni
"preparar el terreno" con stubs: un vk_common sin device real no se puede verificar. El stack
CMake del repo (CMakeLists.txt + CMakePresets.json) existe pero no se ha ejercitado en esta
máquina — parte de tu tarea es dejarlo funcionando donde sí haya toolchain.

## Objetivo

Crear `src/backends/vk_common/`: el módulo de infraestructura Vulkan que B04 (compute offline) y
B06 (tiempo real) comparten — inicialización de device, memoria, colas, upload de buffers y
compilación de shaders en build. Sin lógica de render ni de escena (eso es de B04/B06).

## Requisitos

1. **Dependencias vía FetchContent** (stack ya decidido en CLAUDE.md): `volk` (loader),
   `VulkanMemoryAllocator` (VMA), `vk-bootstrap` (selección instancia/device). GLFW/ImGui NO van
   aquí (son de B06).
2. **`VulkanContext`**: crea instancia (validation layers en Debug), selecciona physical device
   con Vulkan 1.3 + features requeridas (`synchronization2`, `bufferDeviceAddress`; los feature
   bits de ray query los consulta pero NO los exige — eso decide B06), device + colas (compute y,
   si existe, graphics). Destrucción limpia (sin objetos vivos al salir; validation layers en silencio).
3. **Upload helpers**: crear buffer device-local vía staging + copy; readback GPU→CPU. API mínima
   estilo `create_buffer(size, usage)`, `upload(span)`, `download(span)`.
4. **Compilación de shaders**: regla CMake `glslc` GLSL → SPIR-V hacia `build/shaders/` con
   dependencias correctas (editar el .comp recompila).
5. **Detección para la CLI**: función `vk_available()` (instancia + device 1.3 presentes) que
   `rayo info --backends` usará para listar backends GPU como disponibles/no disponibles
   (cablearlo en `info` entra aquí; los backends reales llegan en B04/B06).
6. Invariante 7 (documental): este módulo es donde se absorberán las diferencias de convención
   (Y-flip, depth [0,1]) — deja el comentario/hook, no hay aún nada que absorber.

## Restricciones

- Invariante 1: NADA de vk_common se incluye desde `core` (dirección de dependencia:
  vk_common → core permitida solo si hiciera falta; la inversa jamás).
- No introducir lógica de escena/render aquí (tabla de responsabilidades de docs/02).

## Entregables

1. `src/backends/vk_common/` (contexto, upload, shaders CMake) + integración en CMakePresets.
2. Test/smoke ejecutable `tests/unit/test_vk_context.cpp` (o target aparte si Catch2 no encaja
   con GPU): crea contexto, sube 1 MiB con patrón conocido, lo baja, compara; compila un shader
   trivial y verifica el SPIR-V en build.
3. Reporte con la salida de `vulkaninfo --summary`, GPU usada y estado de validation layers.

## Aceptación y verificación

1. `cmake --preset debug && cmake --build --preset debug` limpio (sin warnings nuevos).
2. Smoke test en verde: round-trip de buffer byte-idéntico; cero mensajes de validation layer.
3. `rayo info --backends` reporta la disponibilidad Vulkan correctamente (probar también en una
   máquina sin driver si puedes — debe degradar con mensaje, no crashear).
4. El build CPU-only sigue funcionando **sin** Vulkan SDK instalado (los targets vk_* se saltan
   con un `option()`/detección — el proyecto no puede volverse rehén del SDK).

## Persistencia

- Sin ADR nuevo si sigues el stack decidido (volk+VMA+vk-bootstrap, ADR-0004/CLAUDE.md). Cualquier
  sustitución del stack SÍ requiere ADR.
- AITL: registra GPU/driver/SDK con que verificaste (dato de reproducibilidad para B04/B05).
