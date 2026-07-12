# SPEC-E06 — Campo de esferas (escena generada + benchmark del intersector)

## Meta

- **ID**: SPEC-E06 · **Ola**: 1 · **Fase roadmap**: F3 (prepara F4: es el benchmark que B02/BVH debe acelerar)
- **Dependencias**: ninguna · **ADRs relevantes**: 0012, 0016
- **Toca código**: solo `tools/` (script generador Python; `src/` intocable)
- **Rama sugerida**: `feat/e06-campo-esferas` · **Tamaño**: pequeño (≤ 1 h)
- Lee primero `specs/README.md`. Referencia visual verificada (draft 16 spp):
  `specs/escenas/ref/e06-campo-draft.png`.

## Objetivo

Crear el generador `tools/gen-esferas.py` (determinista, semilla fija) que produce
`scenes/campo-esferas.json`: homenaje a la escena final de *Ray Tracing in One Weekend* con
~468 esferas (verificado). Doble propósito: (a) escena vistosa con cielo, DoF y los tres
materiales; (b) **benchmark oficial del intersector lineal** — su tiempo de render queda
registrado y SPEC-B02 (BVH) debe reducirlo ≥ 10×.

**No-objetivos**: optimizar nada; la lentitud relativa ES el dato.

## Requisitos

Contenido EXACTO del generador (ya verificado: produce 468 objetos y renderiza correcto — cópialo
verbatim; si necesitas desviarte, justifícalo en el reporte):

```python
#!/usr/bin/env python3
"""Genera la escena campo-esferas.json (homenaje a la escena final de RTiOW).

Determinista: misma semilla => mismo JSON byte a byte.
Uso: python3 tools/gen-esferas.py [--draft] [-o salida.json]
  --draft  baja resolucion/spp para iterar (400x225 @ 16 spp)
"""
import argparse
import json
import math
import random

SEED = 7
BIG = [(0.0, 1.0, 0.0), (-4.0, 1.0, 0.0), (4.0, 1.0, 0.0)]


def build(draft: bool) -> dict:
    rng = random.Random(SEED)
    objects = []

    # suelo (quad enorme; el parser no tiene 'plane')
    objects.append({
        "shape": {"type": "quad", "Q": [-60, 0, -60], "u": [120, 0, 0], "v": [0, 0, 120]},
        "material": {"type": "lambertian", "albedo": [0.5, 0.5, 0.5]},
    })

    # tres protagonistas
    objects.append({
        "shape": {"type": "sphere", "center": [0, 1, 0], "radius": 1.0},
        "material": {"type": "dielectric", "ior": 1.5},
    })
    objects.append({
        "shape": {"type": "sphere", "center": [-4, 1, 0], "radius": 1.0},
        "material": {"type": "lambertian", "albedo": [0.4, 0.2, 0.1]},
    })
    objects.append({
        "shape": {"type": "sphere", "center": [4, 1, 0], "radius": 1.0},
        "material": {"type": "metal", "albedo": [0.7, 0.6, 0.5], "fuzz": 0.0},
    })

    # campo de esferas pequenas
    for a in range(-11, 11):
        for b in range(-11, 11):
            r = 0.2
            cx = a + 0.9 * rng.random()
            cz = b + 0.9 * rng.random()
            if any(math.hypot(cx - bx, cz - bz) < 1.5 for bx, _, bz in BIG):
                continue
            choice = rng.random()
            if choice < 0.75:
                albedo = [round(rng.random() * rng.random(), 3) for _ in range(3)]
                mat = {"type": "lambertian", "albedo": albedo}
            elif choice < 0.92:
                albedo = [round(0.5 + 0.5 * rng.random(), 3) for _ in range(3)]
                mat = {"type": "metal", "albedo": albedo, "fuzz": round(0.5 * rng.random(), 3)}
            else:
                mat = {"type": "dielectric", "ior": 1.5}
            objects.append({
                "shape": {"type": "sphere", "center": [round(cx, 3), r, round(cz, 3)], "radius": r},
                "material": mat,
            })

    return {
        "version": 1,
        "background": [0.70, 0.80, 1.00],
        "camera": {
            "type": "pinhole",
            "position": [13, 2, 3],
            "look_at": [0, 0, 0],
            "fov_y": 20,
            "defocus_angle": 0.6,
            "focus_dist": 10.0,
        },
        "render": {
            "resolution": [400, 225] if draft else [800, 450],
            "spp": 16 if draft else 100,
            "integrator": {"type": "path", "max_depth": 50},
        },
        "objects": objects,
    }


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--draft", action="store_true")
    ap.add_argument("-o", "--output", default="scenes/campo-esferas.json")
    args = ap.parse_args()
    scene = build(args.draft)
    with open(args.output, "w") as f:
        json.dump(scene, f, indent=2)
        f.write("\n")
    print(f"{args.output}: {len(scene['objects'])} objetos "
          f"({scene['render']['resolution']} @ {scene['render']['spp']} spp)")


if __name__ == "__main__":
    main()
```

Notas de diseño (no las cambies sin justificar): sin luces emisivas — ilumina el `background`
(la lista de luces queda vacía y el integrador lo tolera, verificado); el suelo es un quad
enorme porque no existe `plane`; DoF suave (`defocus_angle 0.6`) como en RTiOW.

## Restricciones

- `src/` y `schemas/` intocables. El script vive en `tools/` (mismo lugar que `render-all.sh`).
- La escena generada SÍ se commitea/entrega como archivo (no solo el generador): es parte del
  corpus de escenas y del benchmark.

## Entregables

1. `tools/gen-esferas.py` (verbatim de arriba).
2. `scenes/campo-esferas.json` (generado, versión final 800×450 @ 100 spp).
3. `renders/campo-esferas.png` + **tiempo de render medido con `time`** (dato del benchmark).
4. Reporte con: nº de objetos, tiempo draft y tiempo final, máquina/flags de build.

## Aceptación y verificación

1. `python3 tools/gen-esferas.py --draft -o /tmp/campo-draft.json` → imprime **468 objetos**;
   ejecutarlo dos veces produce archivos idénticos (`diff` limpio — determinismo).
2. `./build/rayo validate` OK sobre ambas versiones.
3. Draft comparable a `ref/e06-campo-draft.png`: tres esferas grandes (vidrio centro, mate café
   izquierda, metal espejo derecha reflejando el campo), decenas de esferas de colores, cielo
   celeste, horizonte limpio. Tiempo draft de referencia al escribir esta spec: **~5 s**.
4. Render final: registra el tiempo (estimación: 2–4 min single-thread). Ese número es el
   **baseline del benchmark**: anótalo en el reporte Y como línea en `renders/render-log.csv`
   (formato de `tools/render-all.sh`: escena, resolución, spp, segundos, fecha).
5. La imagen final no debe tener acné de sombra (puntos negros en el suelo) — si aparece,
   repórtalo (sería una regresión de épsilon del intersector, no de la escena).

## Persistencia

- Sin ADR. Captura AITL con el tiempo baseline (SPEC-B02 lo consumirá como criterio: ≥ 10× más
  rápido con BVH, mismo spp/resolución).
