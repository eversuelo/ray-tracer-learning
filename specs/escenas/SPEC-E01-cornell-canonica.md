# SPEC-E01 — Cornell Box canónica (cajas rotadas como quads)

## Meta

- **ID**: SPEC-E01 · **Ola**: 1 · **Fase roadmap**: F3 (escenas declarativas)
- **Dependencias**: ninguna · **ADRs relevantes**: 0012 (parsing JSON), 0013 (quads/luces de área), 0016 (integrador)
- **Toca código**: NO — solo un archivo de escena JSON
- **Rama sugerida**: `feat/e01-cornell-canonica` · **Tamaño**: pequeño (≤ 1 h)
- Lee primero `specs/README.md` (convenciones, build, contrato del parser).

## Objetivo

Crear `scenes/cornell-canonica.json`: la Cornell Box "de libro" (*Ray Tracing: The Next Week*),
que sustituye las dos esferas de `scenes/cornell.json` por los dos prismas clásicos — caja alta
165×330×165 rotada +15° y caja baja 165³ rotada −18° — expresados como **12 quads con coordenadas
precalculadas** (el schema no tiene transformaciones; los vértices ya vienen rotados/trasladados).

**No-objetivos**: no modificar `scenes/cornell.json` (sigue siendo escena de contrato), no añadir
primitivas ni transforms al parser.

## Requisitos

Contenido EXACTO de la escena (las coordenadas ya fueron verificadas con un render: no las
recalcules ni las "corrijas"; provienen de rotar la caja local con
`x' = cosθ·x + sinθ·z; z' = −sinθ·x + cosθ·z` y trasladar — caja alta: rot_y(15°)+[265,0,295];
caja baja: rot_y(−18°)+[130,0,65]; normales hacia afuera):

```json
{
  "version": 1,
  "camera": {
    "type": "pinhole",
    "position": [278, 278, -800],
    "look_at": [278, 278, 0],
    "fov_y": 40,
    "defocus_angle": 0,
    "focus_dist": 10
  },
  "render": {
    "resolution": [600, 600],
    "spp": 500,
    "integrator": { "type": "path", "max_depth": 50 }
  },
  "objects": [
    { "shape": { "type": "quad", "Q": [555, 0, 0], "u": [0, 555, 0], "v": [0, 0, 555] },
      "material": { "type": "lambertian", "albedo": [0.12, 0.45, 0.15] } },
    { "shape": { "type": "quad", "Q": [0, 0, 555], "u": [0, 555, 0], "v": [0, 0, -555] },
      "material": { "type": "lambertian", "albedo": [0.65, 0.05, 0.05] } },
    { "shape": { "type": "quad", "Q": [0, 0, 0], "u": [555, 0, 0], "v": [0, 0, 555] },
      "material": { "type": "lambertian", "albedo": [0.73, 0.73, 0.73] } },
    { "shape": { "type": "quad", "Q": [555, 555, 555], "u": [-555, 0, 0], "v": [0, 0, -555] },
      "material": { "type": "lambertian", "albedo": [0.73, 0.73, 0.73] } },
    { "shape": { "type": "quad", "Q": [0, 0, 555], "u": [555, 0, 0], "v": [0, 555, 0] },
      "material": { "type": "lambertian", "albedo": [0.73, 0.73, 0.73] } },
    { "shape": { "type": "quad", "Q": [213, 554, 227], "u": [130, 0, 0], "v": [0, 0, 105] },
      "material": { "type": "diffuse_light", "emit": [15, 15, 15] } },

    { "shape": { "type": "quad", "Q": [307.71, 0, 454.38], "u": [159.38, 0, -42.71], "v": [0, 330, 0] },
      "material": { "type": "lambertian", "albedo": [0.73, 0.73, 0.73] } },
    { "shape": { "type": "quad", "Q": [424.38, 0, 252.29], "u": [-159.38, 0, 42.71], "v": [0, 330, 0] },
      "material": { "type": "lambertian", "albedo": [0.73, 0.73, 0.73] } },
    { "shape": { "type": "quad", "Q": [265.0, 0, 295.0], "u": [42.71, 0, 159.38], "v": [0, 330, 0] },
      "material": { "type": "lambertian", "albedo": [0.73, 0.73, 0.73] } },
    { "shape": { "type": "quad", "Q": [467.08, 0, 411.67], "u": [-42.71, 0, -159.38], "v": [0, 330, 0] },
      "material": { "type": "lambertian", "albedo": [0.73, 0.73, 0.73] } },
    { "shape": { "type": "quad", "Q": [307.71, 330, 454.38], "u": [159.38, 0, -42.71], "v": [-42.71, 0, -159.38] },
      "material": { "type": "lambertian", "albedo": [0.73, 0.73, 0.73] } },
    { "shape": { "type": "quad", "Q": [265.0, 0, 295.0], "u": [159.38, 0, -42.71], "v": [42.71, 0, 159.38] },
      "material": { "type": "lambertian", "albedo": [0.73, 0.73, 0.73] } },

    { "shape": { "type": "quad", "Q": [79.01, 0, 221.92], "u": [156.92, 0, 50.99], "v": [0, 165, 0] },
      "material": { "type": "lambertian", "albedo": [0.73, 0.73, 0.73] } },
    { "shape": { "type": "quad", "Q": [286.92, 0, 115.99], "u": [-156.92, 0, -50.99], "v": [0, 165, 0] },
      "material": { "type": "lambertian", "albedo": [0.73, 0.73, 0.73] } },
    { "shape": { "type": "quad", "Q": [130.0, 0, 65.0], "u": [-50.99, 0, 156.92], "v": [0, 165, 0] },
      "material": { "type": "lambertian", "albedo": [0.73, 0.73, 0.73] } },
    { "shape": { "type": "quad", "Q": [235.94, 0, 272.91], "u": [50.99, 0, -156.92], "v": [0, 165, 0] },
      "material": { "type": "lambertian", "albedo": [0.73, 0.73, 0.73] } },
    { "shape": { "type": "quad", "Q": [79.01, 165, 221.92], "u": [156.92, 0, 50.99], "v": [50.99, 0, -156.92] },
      "material": { "type": "lambertian", "albedo": [0.73, 0.73, 0.73] } },
    { "shape": { "type": "quad", "Q": [130.0, 0, 65.0], "u": [156.92, 0, 50.99], "v": [-50.99, 0, 156.92] },
      "material": { "type": "lambertian", "albedo": [0.73, 0.73, 0.73] } }
  ]
}
```

Orden de los bloques de cajas: alta = frente, atrás, izquierda, derecha, tapa, base;
baja = ídem. Las bases (y=0) son invisibles pero se incluyen por completitud del sólido.

## Restricciones

- Invariantes 6 y 7 de `CLAUDE.md` (unidades/orientación) ya están satisfechos por los datos: no
  cambies signos ni orientaciones de `u`/`v`.
- No toques `src/` ni `schemas/`.

## Entregables

1. `scenes/cornell-canonica.json` (contenido de arriba, verbatim).
2. `renders/cornell-canonica.png` — render final 600×600 @ 500 spp.
3. Reporte con tiempos y luminancia media del draft (ver abajo).

## Aceptación y verificación

1. `./build/rayo validate scenes/cornell-canonica.json` → "Escena válida".
2. **Draft de control**: copia temporal con `resolution [300,300]`, `spp 32`, `max_depth 8`;
   renderiza a `.ppm` y mide con el script de luminancia del README.
   - Referencia medida al escribir esta spec: **mean_luminance = 0.2348** (draft tomó ~3.6 s).
   - Criterio: `0.20 ≤ mean_luminance ≤ 0.27` (tolerancia por RNG sin semilla).
3. **Inspección visual del draft** (léelo como imagen): caja ALTA al fondo-izquierda con dos caras
   visibles (frente hacia la cámara, costado derecho en penumbra); caja BAJA al frente-derecha;
   ambas proyectan sombra suave sobre el piso; ninguna cara "faltante" (agujeros negros) ni
   z-fighting; paredes izquierda verde / derecha roja como en `cornell.png` actual.
4. Render final 600×600 @ 500 spp a `renders/cornell-canonica.png` (estimado: ~4–6 min
   single-thread). Sin fireflies masivos (píxeles blancos aislados abundantes = regresión del
   integrador, no de la escena — repórtalo).

## Persistencia

- No requiere ADR (no hay decisión nueva: es composición con capacidades existentes).
- Añade la escena a la lista de "Estado actual" de `CLAUDE.md` solo si esa sección enumera escenas.
- `aitl capture-session --project ray-tracer-learning` al cerrar.
