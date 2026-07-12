# 03 — Instrucciones del proyecto (guía de consulta y trabajo)

Este documento es tu manual operativo: cómo avanzar, cómo consultar a Claude, cuándo escribir ADRs
y cómo se ve "terminado".

## Roadmap: fases → milestones

| Fase | Milestone | Entregable clave | Módulo del learning path |
|---|---|---|---|
| F0 | v0.1 | Bootstrap: CMake, `rt::math` con tests, salida PNG, CLI `--demo` | M0 |
| F1 | v0.2 | Ray tracer CPU estilo RTiOW: esfera, plano/quad, 3 materiales | M1 |
| F2 | v0.3 | Path tracer PBR: GGX, NEE, white furnace en verde | M2 |
| F3 | v0.4 | Escenas JSON + schema, factories, `rayo render/validate/info`, goldens | M3 |
| F4 | v0.5 | Mallas OBJ + BVH iterativo, Bunny, `rayo bench` | M4 |
| F5 | v0.6 | Backend `vk-compute` con paridad CPU↔GPU | M5 |
| F6 | v0.7 | `rayo view` tiempo real (ray query + BLAS/TLAS, ImGui) | M6 |
| F7 | v0.8 | Capa física: cámara real, exposición, motion blur, `car-cam.json` | M7 |

Regla de avance: no se abre una fase si el checkpoint de la anterior no está completo. Está permitido
*leer* adelante; no está permitido *construir* adelante (evita castillos sobre arena).

## Flujo por sesión de trabajo

1. Abre `CLAUDE.md` → sección "Estado actual" (actualízala al cerrar).
2. Elige una tarea de la fase actual (una sola; tamaño ≤ 1 sesión).
3. Lee los ADRs que la tarea toque.
4. Test primero cuando aplique (math, intersecciones, parsing, BSDF).
5. Implementa → `tools/check.sh` (build + tests + format) → goldens si cambió la imagen.
6. Commit convencional (`feat:`, `fix:`, `test:`, `docs:`, `refactor:`) con justificación si tocaste goldens.

## Cómo consultar a Claude (plantillas)

Para nueva funcionalidad:

```
[Contexto] Proyecto Rayo, fase F2 (módulo M2). ADRs relevantes: 0007, 0008, 0012.
[Objetivo] Implementar la BRDF Cook–Torrance con GGX (Walter 2007) en core/materials,
           con importance sampling del NDF.
[Restricciones] Respetar invariantes de CLAUDE.md (en especial 1, 5 y 6). TDD: tests de
                reciprocidad y white furnace antes de la implementación.
[Entrega] Código + tests + material "principled" registrado + escena de ejemplo + golden.
```

Para entender teoría (modo estudio, sin código):

```
[Modo estudio] Estoy en M2. Explícame la ecuación de render término a término y por qué el
estimador Monte Carlo divide entre la PDF. Nivel licenciatura, con un ejemplo numérico de
1 rebote. No escribas código todavía.
```

Para depurar:

```
[Bug] Fase F5. La imagen GPU sale más oscura que la CPU en cornell.json (FLIP=0.18).
Adjunto: kernel GLSL + ruta CPU equivalente. Hipótesis a revisar primero: PDF del muestreo
coseno, conversión sRGB duplicada, orden de acumulación. Propón un experimento mínimo por hipótesis.
```

Para decisiones:

```
[Decisión] ¿Ray query en compute o ray tracing pipeline con SBT para F6? Compara con la
plantilla ADR-0000 (pros/contras/consecuencias) y recomienda. Si aceptamos, redacta el ADR.
```

## Proceso ADR

- **Cuándo escribir uno**: la decisión afecta a más de un módulo, es cara de revertir, o el trade-off
  no es obvio (si dudas, escríbelo: son 30 líneas).
- **Cómo**: copia `docs/adr/0000-plantilla.md`, numera secuencial, estado `Propuesta`.
- **Estados**: `Propuesta → Aceptada → Reemplazada por ADR-XXXX`. Nunca se borra un ADR; se reemplaza.
- **Dónde se citan**: en el PR que implementa la decisión y en `CLAUDE.md` si crea un invariante.

## Convenciones

- Archivos y funciones `snake_case`; tipos `PascalCase`; miembros `m_` o sufijo `_` (elige uno en F0 y no cambies).
- clang-format obligatorio (config en la raíz); warnings como errores en CI local.
- Ramas: `feat/f2-ggx`, `fix/f5-parity-dark`. PRs pequeños (< ~400 líneas netas cuando sea posible).
- Escenas de ejemplo viven en `scenes/` y son parte del contrato: si un cambio las rompe, es breaking.

## FAQ

- **¿Y si mejor Rust?** — Ya decidido con alternativas evaluadas: ADR-0001. Cambiarlo = ADR que lo reemplace.
- **¿OptiX/CUDA para GPU?** — ADR-0004: Vulkan es la única API GPU (portabilidad + un solo stack). OptiX
  podría ser un backend futuro gracias al paso de compilación de escena (ADR-0003).
- **¿Denoiser ya?** — No antes de F6 completo. La acumulación temporal del viewer es el "denoiser" de esta etapa.
- **¿Texturas cuándo?** — Backlog post-F7 (learning path, sección final). El sistema de materiales ya
  deja el hueco (`base_color` escalar hoy, texturable mañana).
- **¿Puedo saltarme M2 e ir a Vulkan?** — Puedes, y tendrás un renderer rápido que no sabes si es correcto.
  El orden CPU-primero existe para que la GPU tenga una referencia contra la cual validarse.
