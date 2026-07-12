# SPEC-M02 — BRDF microfacet conductor (GGX iso + anisotrópico, Fresnel de conductor)

## Meta

- **ID**: SPEC-M02 · **Ola**: 6 · **Fase roadmap**: F4 (materiales avanzados)
- **Dependencias**: B01 (RNG con semilla — los tests de χ² y furnace lo exigen). Independiente de M01.
- **ADRs relevantes**: 0006 (interfaz materiales), 0007 (materiales PBR), 0014/0016 (NEE+MIS)
- **Referencia teórica**: pbr-book 4ed §8.4 (muestreo), §9.3 *Conductor BRDF*, §9.5–9.7 *Roughness Using Microfacet Theory* (distribución Trowbridge-Reitz/GGX, Smith G, muestreo VNDF, remapeo de roughness)
- **Toca código**: SÍ — `src/core` (+ registro en parser/factory)
- **Rama sugerida**: `feat/m02-conductor-ggx` · **Tamaño**: grande (1 sesión)
- Lee primero `specs/README.md`. Imagen objetivo de la ola: `specs/estudio/ref/target-material-study.png` — TODOS sus materiales son este BRDF con distintos parámetros.

## Objetivo

Material `conductor`: microfacetas Trowbridge-Reitz (GGX) con sombreado-enmascaramiento de Smith,
Fresnel de conductor aproximado por Schlick sobre `F0` RGB, **anisotropía** (α_x ≠ α_y para el
acabado "cepillado/directional" del target) y muestreo por VNDF. Sustituye al `metal` fuzz para
todo trabajo serio (el `metal` queda como legado; deuda "fuzz como delta" muere aquí).

**No-objetivos**: Fresnel espectral con η+k complejos (F0 Schlick basta para el estudio),
transmisión rugosa (dielectric rugoso), multiple scattering entre microfacetas (energía perdida
a roughness alta se acepta y se documenta), texturas de roughness.

## Requisitos

1. **Contrato JSON** del material:

```json
{ "material": { "type": "conductor",
                "f0": [0.91, 0.92, 0.92],
                "roughness": 0.25,
                "anisotropy": 0.0,
                "rotation": 0.0 } }
```

   - `f0`: reflectancia a incidencia normal (RGB lineal). `roughness` ∈ [0,1] perceptual.
   - **Remapeo pbrt**: α = roughness² (§9.5). Con `anisotropy` a ∈ (−1,1):
     `α_x = α·(1+a)`, `α_y = α·(1−a)` (clamp inferior 1e-4).
   - `rotation` (grados): gira el marco tangencial alrededor de la normal — orienta el "cepillado".
   - `roughness < 0.005` ⇒ degenerar a espejo perfecto (delta, como el `metal fuzz=0` actual):
     sin NEE (pdf 0), reflexión determinista con F de Schlick.
2. **Implementación** (en el marco local de shading, +Z = normal; construye la base tangencial
   desde la normal de shading con el método de Duff et al. que ya use el core, o añádelo):
   - `D(ωh)` Trowbridge-Reitz anisotrópica (pbrt §9.6, ec. de D con α_x/α_y).
   - `G(ωo,ωi)` Smith separable con Λ (pbrt §9.6.2).
   - `F(ωo·ωh)` Schlick: `F0 + (1−F0)(1−cosθ)⁵`.
   - `f = D·G·F / (4·cosθo·cosθi)`; recíproco y con conservación de energía (furnace ≤ 1).
   - **Muestreo VNDF** (pbrt §9.6.4: distribución de normales visibles) con su
     `pdf = D_visible(ωh) / (4·(ωo·ωh))`. Nada de muestrear D a secas: el ruido a roughness
     alta con luces de área delataría la diferencia.
3. **Integración con NEE+MIS** (ADR-0016): el material expone `f()`, `sample()`, `pdf()` de la
   interfaz existente; el integrador NO cambia. La rama delta reporta `pdf=0` y se salta NEE
   (mismo tratamiento que el `metal` actual).
4. **Parámetros de la imagen objetivo** (valores 8-bit del cartel → lineal aproximado; fija estos
   nombres en un comentario del JSON de M04 para trazabilidad):

| Acabado | f0 (lineal aprox.) | roughness | anisotropy |
|---|---|---|---|
| polished | [0.53,0.53,0.53]→lineal ≈ [0.24,0.24,0.24] · usa mejor F0 aluminio [0.91,0.92,0.92] | 0.16 | 0 |
| directional (cepillado) | como polished | 0.35 | **0.8** + `rotation` 90 |
| oxidized | ≈ [0.15,0.15,0.15] | 0.78 | 0 |
| sandblasted | como polished | 0.71 | 0 |
| anodized | [0.0, 0.10, 1.0]·escala F0 azul ≈ [0.02,0.31,0.95] | 0.24 | 0 |

   (La tabla es de partida: M04 calibra visualmente contra el target y documenta lo que cambie.)

## Restricciones

- Invariante 1 (core sin I/O) y 2 (registro por factory si B01 aterrizó; si no, el `if` del parser
  con TODO explícito).
- Invariante 5: `sample()` recibe el RNG del integrador; nada de estado global.
- No toques el `metal` existente (las escenas E02/E05 lo referencian; no-regresión).

## Entregables

1. `src/core/conductor.hpp` (o el layout que dicte la arquitectura) + registro.
2. Tests (`tests/unit/test_conductor.cpp`), con semilla fija:
   - **Reciprocidad**: `f(ωo,ωi)=f(ωi,ωo)` en ≥1000 pares aleatorios.
   - **White furnace débil**: con F0=1 y G=1 forzada, la integral MC de `f·cosθ` sobre la esfera
     ≈ 1 (±2%) para α ∈ {0.1, 0.4, 0.9} (valida D y el Jacobiano del muestreo, pbrt §9.6.3).
   - **Consistencia sample/pdf**: pdf(sample()) > 0 y el estimador `f·cos/pdf` acotado.
   - **Anisotropía**: con a=0.8, el lóbulo reflejado es más ancho en la dirección tangente x que
     en y (compara varianzas de las muestras proyectadas).
3. `scenes/m02-conductor-smoke.json`: 5 esferas (r 0.5, en línea) con los 5 acabados de la tabla
   sobre suelo lambertian 0.5, luz quad cenital 3×1 — `renders/m02-conductor-smoke.png`
   (800×300, 256 spp). No requiere M01: esferas bastan para el smoke.

## Aceptación y verificación

1. Tests en verde con semilla fija (reproducibles).
2. En el smoke: polished refleja la luz como highlight nítido; directional lo estira en UNA
   dirección; oxidized/sandblasted son mates sin fireflies; anodized es azul saturado con
   highlight blanco-azulado. Sin píxeles NaN/negros (verifica con el medidor de luminancia).
3. No-regresión: `barrido-materiales.json` y `cornell-canonica.json` renderizan igual que antes
   (misma semilla ⇒ misma imagen si B01 aterrizó; si no, luminancia media ±2%).

## Persistencia

Igual que M01: capture-session + una memoria por hallazgo (project `ray-tracer-learning`) — aquí
interesan especialmente: la validación del VNDF (qué test lo cazó si salió mal), y la calibración
F0/roughness final contra el target. ADR nuevo si cambias la interfaz de materiales.
