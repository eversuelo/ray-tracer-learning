# SPEC-M03 — Set de estudio: iluminación softbox, ciclorama y tone mapping

## Meta

- **ID**: SPEC-M03 · **Ola**: 6 · **Fase roadmap**: F4 (hito visual)
- **Dependencias**: M01 (ciclorama malla), B01 (clamp de fireflies). M02 solo para el render de
  validación final (puede avanzarse en paralelo con esferas lambertian).
- **ADRs relevantes**: 0013 (area lights), 0016 (integrador), 0010 (salida de imagen)
- **Referencia teórica**: pbr-book 4ed §12.5 *Area Lights*, §5.4 *Film and Imaging* (sensor,
  exposición); el tone map ACES es el fit de Narkowicz 2015 (fuera de pbrt; estándar de industria).
- **Toca código**: SÍ — `src/core/film`, parser (bloque `render`)
- **Rama sugerida**: `feat/m03-estudio-tonemap` · **Tamaño**: medio (½–1 sesión)
- Lee primero `specs/README.md`. Imagen objetivo: `specs/estudio/ref/target-material-study.png`.

## Objetivo

Reproducir la **fotografía de estudio** del target: fondo ciclorama con degradado suave y viñeta
natural, iluminación de softbox (highlights rectangulares alargados en los materiales pulidos,
sombras suaves bajo los objetos) y un pipeline de salida con **exposición + tone mapping** que
no queme los highlights ni aplaste los medios.

**No-objetivos**: HDRI/environment maps con importance sampling (ADR futuro), luces con IES,
denoising, bloom/glare.

## Requisitos

1. **Film / bloque `render` del JSON** (extensión retro-compatible; defaults = comportamiento actual):

```json
"render": { "resolution": [1920,1080], "spp": 1024,
            "integrator": { "max_depth": 24 },
            "film": { "exposure": 0.0, "tonemap": "aces" } }
```

   - `exposure`: stops (multiplica radiancia por 2^exposure ANTES del tone map).
   - `tonemap`: `"linear"` (default, actual: clamp+sRGB) | `"aces"` (fit Narkowicz:
     `x(2.51x+0.03)/(x(2.43x+0.59)+0.14)` por canal, luego sRGB). Documenta en el código que es
     un fit, no la RRT/ODT completa.
   - Invariante 6 intacto: TODO en lineal hasta el film; sRGB solo al escribir.
2. **Set de estudio** (JSON reutilizable `scenes/estudio-base.json` que M04 copia/extiende):
   - Ciclorama de M01 (`scenes/assets/cyclorama.obj`), lambertian `[0.80,0.79,0.78]` (gris cálido
     neutro del target).
   - **Key softbox**: quad emisivo 3.0×2.0 m arriba-izquierda a 45° (posición sugerida: centro
     `(-2.5, 4.0, 2.5)` apuntando al origen), `emit` neutro-cálido `[18,17.5,17]`. Es el que dibuja
     el highlight rectangular en las bolas pulidas.
   - **Fill**: quad 2×2 m a la derecha, bajo (`(3.0, 1.8, 2.0)`), `emit [4,4,4.4]` (frío tenue).
   - **Rim/top strip**: quad 4×0.5 m cenital trasero `(0, 4.5, -1.5)`, `emit [8,8,8]` — separa
     los objetos del fondo.
   - Recuerda la regla dura: emisión unidireccional; orienta `normal = cross(u,v)` HACIA la escena.
   - `background [0,0,0]`: TODO el degradado del fondo debe salir del ciclorama iluminado, como
     en un estudio real (así se consigue la viñeta del target).
3. **Calibración**: con esferas lambertian 0.73 de prueba, luminancia media del render en
   [0.35, 0.55] (expuesto como el target: fondo gris claro, ni high-key quemado ni low-key).
   Ajusta `exposure` del film, no las potencias, para el ajuste fino final.

## Restricciones

- Los tres emisores son `quad` (única primitiva muestreable por NEE). El ciclorama NO emite.
- No cambies el integrador; esta spec es film + escena.
- El tone map se aplica también al camino PPM (mismo film), no solo a PNG.

## Entregables

1. Film extendido (`exposure` + `tonemap`) + parsing + tests unitarios del ACES fit
   (0→0, valores altos→asintótico <1, monotonía).
2. `scenes/estudio-base.json` (con 3 esferas lambertian de calibración en fila).
3. `renders/m03-estudio-base.png` — 1280×720, 512 spp, `tonemap aces`.

## Aceptación y verificación

1. Tests film en verde; escenas existentes sin cambio de comportamiento (tonemap default linear).
2. En el render: degradado continuo del ciclorama sin arista suelo/pared; sombras suaves con
   penumbra visible bajo las esferas; highlight RECTANGULAR del softbox legible en una esfera
   de prueba metal/conductor pulida colocada al centro; sin fireflies (clamp de B01 activo).
3. Luminancia media en [0.35, 0.55] (medidor estándar del README).
4. `aces` vs `linear` del mismo render: el ACES retiene detalle en el highlight del softbox
   (adjunta ambos crops en el reporte).

## Persistencia

capture-session + memorias por hallazgo (project `ray-tracer-learning`): la receta de luces
calibrada final (posiciones/emisiones exactas si difieren de las sugeridas) es ORO para M04 —
persístela como memoria aunque también quede en el JSON.
