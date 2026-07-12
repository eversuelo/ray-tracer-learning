# SPEC-E04 — Esfera hueca de vidrio + reparación de three-spheres

## Meta

- **ID**: SPEC-E04 · **Ola**: 1 · **Fase roadmap**: F3
- **Dependencias**: ninguna (la variante B remite a SPEC-B01) · **ADRs relevantes**: 0007 (dieléctrico), 0016
- **Toca código**: NO — solo JSON
- **Rama sugerida**: `feat/e04-esfera-hueca` · **Tamaño**: pequeño (≤ 1 h)
- Lee primero `specs/README.md`. Referencias visuales verificadas:
  `specs/escenas/ref/e04-hueca-variante-a.png` (hueca) vs `ref/e04-control-solida.png` (sólida).

## Contexto: dos hallazgos verificados que motivan esta spec

1. **El truco RTOW de radio negativo es un no-op silencioso**: el constructor de `Sphere` clampea
   el radio a cero (`src/core/sphere.hpp:11`, `std::fmax(0.0f, radius)`), así que la "burbuja"
   `radius: -0.4` que ya existe en `scenes/three-spheres.json` es una esfera fantasma que no
   interseca nada.
2. **`scenes/three-spheres.json` renderiza negro absoluto hoy** (luminancia media medida: 0.0000):
   no tiene `background` ni luces, y el integrador actual usa fondo negro por defecto (la escena
   quedó rota cuando el integrador pasó a NEE con fondo explícito).

**La alternativa que SÍ funciona hoy (verificada con render)**: burbuja = esfera interior con radio
POSITIVO menor y **ior invertido** `1/1.5 ≈ 0.6667`. Físicamente es la interfaz vidrio→aire: al
entrar a la esfera interior el rayo pasa de medio denso a menos denso, que es exactamente lo que
hace la pared interna de una esfera hueca.

## Objetivo

(a) Crear `scenes/esfera-hueca.json` demostrando el vidrio hueco con la variante ior-invertido, y
(b) reparar `scenes/three-spheres.json` (fondo + burbuja funcional) para que vuelva a ser una
escena viva del contrato.

## Requisitos

### (a) `scenes/esfera-hueca.json`

Base: la composición de three-spheres con fondo cielo. Exacto:

- `background [0.70, 0.80, 1.00]`; cámara `position [0,0,0]`, `look_at [0,0,-1]`, `fov_y 90`,
  `defocus_angle 0`, `focus_dist 1`; render `[400,225]`, `spp 256` final, `max_depth 10`.
- Objetos:
  1. esfera central `[0,0,-1] r 0.5` lambertian `[0.1,0.2,0.5]`
  2. suelo `[0,-100.5,-1] r 100` lambertian `[0.8,0.8,0.0]`
  3. metal `[1,0,-1] r 0.5` albedo `[0.8,0.6,0.2]` fuzz 0
  4. vidrio exterior `[-1,0,-1] r 0.5` dielectric `ior 1.5`
  5. **burbuja** `[-1,0,-1] r 0.4` dielectric `ior 0.6667`

### (b) Reparación de `scenes/three-spheres.json`

- Añadir `"background": [0.70, 0.80, 1.00]` (top-level).
- Reemplazar la esfera fantasma (`radius: -0.4, ior 1.5`) por la burbuja funcional
  (`radius: 0.4, ior: 0.6667`).
- No cambiar nada más (resolución/spp/cámara quedan como están).

## Restricciones

- **No toques `src/core/sphere.hpp`**: quitar el clamp y soportar radio negativo es la
  **variante B**, que pertenece a SPEC-B01(d) — aquí solo se documenta.
- Las escenas del repo son contrato (docs/03): la edición de three-spheres.json es una
  *reparación* (hoy rinde negro), déjalo explícito en tu reporte.

## Entregables

1. `scenes/esfera-hueca.json`.
2. `scenes/three-spheres.json` reparada.
3. `renders/esfera-hueca.png` (256 spp) y `renders/three-spheres.png` (spp del archivo).
4. Reporte con la comparación hueca vs sólida (ver abajo).

## Aceptación y verificación

1. `./build/rayo validate` OK en ambas escenas.
2. **A/B obligatorio**: renderiza `esfera-hueca.json` tal cual, y una copia temporal SIN el objeto
   5 (vidrio sólido). Deben distinguirse a simple vista como en las referencias: la hueca muestra
   el casquete/anillo blanquecino característico; la sólida muestra la imagen invertida nítida del
   suelo/cielo a través del vidrio. Si salen iguales, el ior no se está aplicando — repórtalo.
3. `three-spheres.json` reparada: luminancia media > 0.3 (medida con el script del README; hoy es
   0.0000) y la esfera izquierda se ve hueca.
4. Sin fireflies anómalos alrededor de los vidrios a 256 spp.

## Persistencia

- Sin ADR (composición + reparación). En la memoria AITL registra el hallazgo del clamp con la
  cita `sphere.hpp:11` y que la variante B queda diferida a SPEC-B01(d) — es el tipo de dato que
  evita que otro agente "descubra" el bug de nuevo.
