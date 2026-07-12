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
