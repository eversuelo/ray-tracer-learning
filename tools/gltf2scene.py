#!/usr/bin/env python3
"""gltf2scene.py — convierte un glTF/GLB completo en OBJs por material + escena JSON.

Generaliza el pipeline de mallas externas: un OBJ (v/vt/vn, transforms de nodo
horneados) por cada material del glTF, texturas baseColor extraídas y
convertidas a PPM (requiere PIL), y una escena rayo lista para renderizar
(cámara desde los bounds, cielo y sol). Materiales sin textura → lambertian
con baseColorFactor; metallicFactor alto → metal.

Uso: python3 tools/gltf2scene.py entrada.glb -o scenes/assets/external/villa --scene scenes/villa.json
"""
import argparse
import io
import json
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from importlib import import_module
g2o = import_module("gltf2obj")  # load_gltf, read_accessor, mat_mul, node_matrix, transforms


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("input")
    ap.add_argument("-o", "--out-prefix", required=True, help="prefijo de OBJs/texturas")
    ap.add_argument("--scene", required=True, help="ruta del JSON de escena a escribir")
    ap.add_argument("--height", type=float, default=0.0, help="reescala a esta altura (0 = tal cual)")
    args = ap.parse_args()

    j, buffers = g2o.load_gltf(args.input)
    os.makedirs(os.path.dirname(args.out_prefix) or ".", exist_ok=True)

    # Instancias (mesh, matriz) recorriendo el grafo.
    scene_def = j.get("scenes", [{}])[j.get("scene", 0)]
    ident = [[1.0 if r == c else 0.0 for c in range(4)] for r in range(4)]
    stack = [(n, ident) for n in scene_def.get("nodes", [])]
    instances = []
    while stack:
        ni, parent = stack.pop()
        node = j["nodes"][ni]
        m = g2o.mat_mul(parent, g2o.node_matrix(node))
        if "mesh" in node:
            instances.append((node["mesh"], m))
        for ch in node.get("children", []):
            stack.append((ch, m))
    if not instances:
        instances = [(i, ident) for i in range(len(j.get("meshes", [])))]

    # Agrupa geometría por material.
    per_mat = {}  # mat_idx -> dict(verts, norms, uvs, faces)
    mn = [1e30] * 3
    mx = [-1e30] * 3
    for mesh_idx, m in instances:
        for prim in j["meshes"][mesh_idx].get("primitives", []):
            if prim.get("mode", 4) != 4:
                continue
            mi = prim.get("material", -1)
            g = per_mat.setdefault(mi, {"v": [], "n": [], "t": [], "f": []})
            attrs = prim["attributes"]
            pos = g2o.read_accessor(j, buffers, attrs["POSITION"])
            nrm = g2o.read_accessor(j, buffers, attrs["NORMAL"]) if "NORMAL" in attrs else None
            uv = g2o.read_accessor(j, buffers, attrs["TEXCOORD_0"]) if "TEXCOORD_0" in attrs else None
            idx = g2o.read_accessor(j, buffers, prim["indices"]) if "indices" in prim else list(range(len(pos)))
            base = len(g["v"])
            for k, p in enumerate(pos):
                wp = g2o.transform_point(m, p)
                g["v"].append(wp)
                for i in range(3):
                    mn[i] = min(mn[i], wp[i]); mx[i] = max(mx[i], wp[i])
                if nrm:
                    n = g2o.transform_dir(m, nrm[k])
                    ln = math.sqrt(sum(c * c for c in n)) or 1.0
                    g["n"].append(tuple(c / ln for c in n))
                if uv:
                    g["t"].append((uv[k][0], 1.0 - uv[k][1]))  # glTF v abajo → OBJ v arriba
            for t in range(0, len(idx) - 2, 3):
                g["f"].append((base + idx[t], base + idx[t + 1], base + idx[t + 2]))

    size = [mx[i] - mn[i] for i in range(3)]
    scale = (args.height / size[1]) if args.height > 0 else 1.0
    print(f"bounds min={[round(x,2) for x in mn]} max={[round(x,2) for x in mx]} "
          f"size={[round(x,2) for x in size]} scale={scale:.5f}")

    # Texturas baseColor por material.
    def texture_ppm(mat_idx):
        mat = j["materials"][mat_idx]
        pbr = mat.get("pbrMetallicRoughness", {})
        bct = pbr.get("baseColorTexture")
        if bct is None:
            return None
        tex = j["textures"][bct["index"]]
        src = tex.get("source", tex.get("extensions", {}).get("EXT_texture_webp", {}).get("source"))
        if src is None:
            return None
        img = j["images"][src]
        bv = j["bufferViews"][img["bufferView"]]
        data = buffers[bv["buffer"]][bv.get("byteOffset", 0): bv.get("byteOffset", 0) + bv["byteLength"]]
        out = f"{args.out_prefix}-tex{mat_idx:02d}.ppm"
        if not os.path.exists(out):
            from PIL import Image
            im = Image.open(io.BytesIO(data)).convert("RGB")
            if max(im.size) > 2048:
                im = im.resize((min(im.size[0], 2048), min(im.size[1], 2048)))
            im.save(out)
        return out

    objects = []
    for mi, g in sorted(per_mat.items(), key=lambda kv: -len(kv[1]["f"])):
        if not g["f"]:
            continue
        path = f"{args.out_prefix}-m{mi:02d}.obj"
        with open(path, "w") as f:
            f.write(f"# material {mi} de {os.path.basename(args.input)}\n")
            for v in g["v"]:
                f.write(f"v {v[0]:.5f} {v[1]:.5f} {v[2]:.5f}\n")
            for t in g["t"]:
                f.write(f"vt {t[0]:.5f} {t[1]:.5f}\n")
            for n in g["n"]:
                f.write(f"vn {n[0]:.4f} {n[1]:.4f} {n[2]:.4f}\n")
            has_t, has_n = len(g["t"]) == len(g["v"]), len(g["n"]) == len(g["v"])
            for (a, b, c) in g["f"]:
                if has_t and has_n:
                    f.write(f"f {a+1}/{a+1}/{a+1} {b+1}/{b+1}/{b+1} {c+1}/{c+1}/{c+1}\n")
                elif has_n:
                    f.write(f"f {a+1}//{a+1} {b+1}//{b+1} {c+1}//{c+1}\n")
                else:
                    f.write(f"f {a+1} {b+1} {c+1}\n")

        mat = j["materials"][mi] if 0 <= mi < len(j.get("materials", [])) else {}
        pbr = mat.get("pbrMetallicRoughness", {})
        factor = pbr.get("baseColorFactor", [1, 1, 1, 1])[:3]
        metallic = pbr.get("metallicFactor", 1.0)
        rough = pbr.get("roughnessFactor", 1.0)
        ppm = None
        try:
            ppm = texture_ppm(mi) if mi >= 0 else None
        except Exception as e:
            print(f"WARN material {mi}: textura ilegible ({e})", file=sys.stderr)
        if ppm:
            material = {"type": "textured", "texture": ppm}
            if factor != [1, 1, 1]:
                material["tint"] = [round(c, 4) for c in factor]
        elif metallic >= 0.5 and rough <= 0.6:
            material = {"type": "metal", "albedo": [round(c, 4) for c in factor],
                        "fuzz": round(rough, 3)}
        else:
            material = {"type": "lambertian", "albedo": [round(c, 4) for c in factor]}

        objects.append({
            "shape": {"type": "mesh", "path": path,
                      "translate": [round(-(mn[0] + mx[0]) / 2 * scale, 4),
                                    round(-mn[1] * scale, 4),
                                    round(-(mn[2] + mx[2]) / 2 * scale, 4)],
                      "scale": round(scale, 6), "rotate_y": 0.0},
            "material": material,
        })
        print(f"m{mi:02d}: {len(g['f']):7d} tris  {'tex ' + os.path.basename(ppm) if ppm else material['type']}")

    # Cámara desde los bounds (frontal +z, elevada) + sol + cielo.
    h = size[1] * scale
    w = max(size[0], size[2]) * scale
    cam_d = 1.25 * max(w, h) / (2 * math.tan(math.radians(21)))
    scene = {
        "version": "1.0",
        "background": [0.55, 0.68, 0.9],
        "camera": {"position": [0.35 * w, 0.55 * h + 0.3 * w, cam_d],
                   "look_at": [0.0, 0.45 * h, 0.0], "fov_y": 42.0,
                   "defocus_angle": 0.0, "focus_dist": round(cam_d, 2)},
        "render": {"resolution": [1280, 720], "spp": 128, "seed": 7,
                   "integrator": {"max_depth": 16}},
        "objects": objects + [
            {"shape": {"type": "quad",
                       "Q": [-w * 2, 0.0, w * 2], "u": [w * 4, 0, 0], "v": [0, 0, -w * 4]},
             "material": {"type": "lambertian", "albedo": [0.4, 0.42, 0.38]}},
            {"shape": {"type": "quad",
                       "Q": [-w, h * 2.2 + w, w], "u": [w * 1.6, 0, 0], "v": [0, 0, -w * 1.6]},
             "material": {"type": "diffuse_light", "emit": [16.0, 14.5, 12.0]}},
        ],
    }
    with open(args.scene, "w") as f:
        json.dump(scene, f, indent=2)
    print(f"escena: {args.scene} ({len(objects)} partes)")


if __name__ == "__main__":
    main()
