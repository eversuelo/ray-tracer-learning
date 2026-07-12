#!/usr/bin/env python3
"""gltf-bake-split.py — divide una malla glTF por clusters de color de textura.

Para modelos de un solo material cuyo color vive en baseColorTexture (el motor
no soporta texturas): muestrea baseColor y metallicRoughness por cara (UV del
centroide), agrupa las caras por color con k-means, y escribe un OBJ por
cluster + un reporte con el color lineal medio, metallic y roughness de cada
uno — listo para asignar materiales del motor por grupo en la escena JSON.

Requiere el GLB descomprimido (sin Draco) y las texturas en PPM P6
(convertidas p. ej. con ffmpeg). Python 3 puro.

Uso:
  python3 tools/gltf-bake-split.py modelo.glb base.ppm mr.ppm \
      -o scenes/assets/external/prefijo -k 6
"""
import argparse
import json
import struct
import sys


def load_glb(path):
    raw = open(path, "rb").read()
    off, j, binc = 12, None, None
    while off < len(raw):
        clen, ctype = struct.unpack("<II", raw[off:off + 8])
        if ctype == 0x4E4F534A:
            j = json.loads(raw[off + 8:off + 8 + clen])
        elif ctype == 0x004E4942:
            binc = raw[off + 8:off + 8 + clen]
        off += 8 + clen
    return j, binc


COMP_FMT = {5120: "b", 5121: "B", 5122: "h", 5123: "H", 5125: "I", 5126: "f"}
COMP_SIZE = {5120: 1, 5121: 1, 5122: 2, 5123: 2, 5125: 4, 5126: 4}
TYPE_COUNT = {"SCALAR": 1, "VEC2": 2, "VEC3": 3}


def read_accessor(j, binc, idx):
    acc = j["accessors"][idx]
    ncomp = TYPE_COUNT[acc["type"]]
    fmt, csize = COMP_FMT[acc["componentType"]], COMP_SIZE[acc["componentType"]]
    bv = j["bufferViews"][acc["bufferView"]]
    base = bv.get("byteOffset", 0) + acc.get("byteOffset", 0)
    stride = bv.get("byteStride") or ncomp * csize
    out = []
    for i in range(acc["count"]):
        vals = struct.unpack_from("<" + fmt * ncomp, binc, base + i * stride)
        out.append(vals[0] if ncomp == 1 else vals)
    return out


def load_ppm(path):
    d = open(path, "rb").read()
    if d[:2] != b"P6":
        sys.exit(f"{path}: se esperaba PPM P6")
    p = d.split(maxsplit=4)
    return int(p[1]), int(p[2]), p[4]  # w, h, píxeles RGB8


def sample(tex, u, v):
    w, h, px = tex
    x = int((u % 1.0) * w) % w
    y = int((v % 1.0) * h) % h
    o = 3 * (y * w + x)
    return px[o], px[o + 1], px[o + 2]


def srgb_to_linear(c):
    c /= 255.0
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("glb")
    ap.add_argument("base_ppm")
    ap.add_argument("mr_ppm")
    ap.add_argument("-o", "--out-prefix", required=True)
    ap.add_argument("-k", type=int, default=6)
    args = ap.parse_args()

    j, binc = load_glb(args.glb)
    base_tex = load_ppm(args.base_ppm)
    mr_tex = load_ppm(args.mr_ppm)

    prim = j["meshes"][0]["primitives"][0]
    pos = read_accessor(j, binc, prim["attributes"]["POSITION"])
    nrm = read_accessor(j, binc, prim["attributes"]["NORMAL"])
    uv = read_accessor(j, binc, prim["attributes"]["TEXCOORD_0"])
    idx = read_accessor(j, binc, prim["indices"])
    faces = [(idx[t], idx[t + 1], idx[t + 2]) for t in range(0, len(idx) - 2, 3)]

    # Muestra por cara: promedio de los 3 vértices (sRGB 0-255).
    fcol, fmr = [], []
    for (a, b, c) in faces:
        cs = [sample(base_tex, uv[i][0], uv[i][1]) for i in (a, b, c)]
        ms = [sample(mr_tex, uv[i][0], uv[i][1]) for i in (a, b, c)]
        fcol.append(tuple(sum(x[ch] for x in cs) / 3.0 for ch in range(3)))
        # glTF: G=roughness, B=metallic.
        fmr.append((sum(x[1] for x in ms) / 3.0, sum(x[2] for x in ms) / 3.0))

    # k-means con init por histograma (bins de 32) — determinista.
    from collections import Counter
    hist = Counter((int(c[0]) // 32, int(c[1]) // 32, int(c[2]) // 32) for c in fcol)
    centers = []
    for (bin_key, _) in hist.most_common():
        cand = tuple(v * 32 + 16.0 for v in bin_key)
        if all(sum((cand[ch] - e[ch]) ** 2 for ch in range(3)) > 900 for e in centers):
            centers.append(cand)
        if len(centers) == args.k:
            break

    assign = [0] * len(faces)
    for _ in range(12):
        for i, c in enumerate(fcol):
            best, bd = 0, 1e18
            for ki, ct in enumerate(centers):
                d = (c[0] - ct[0]) ** 2 + (c[1] - ct[1]) ** 2 + (c[2] - ct[2]) ** 2
                if d < bd:
                    bd, best = d, ki
            assign[i] = best
        sums = [[0.0, 0.0, 0.0, 0] for _ in centers]
        for i, c in enumerate(fcol):
            s = sums[assign[i]]
            s[0] += c[0]; s[1] += c[1]; s[2] += c[2]; s[3] += 1
        centers = [
            (s[0] / s[3], s[1] / s[3], s[2] / s[3]) if s[3] else centers[ki]
            for ki, s in enumerate(sums)
        ]

    # Reporte + OBJ por cluster.
    for ki, ct in enumerate(centers):
        members = [i for i, a in enumerate(assign) if a == ki]
        if not members:
            continue
        lin = tuple(round(srgb_to_linear(ch), 3) for ch in ct)
        rough = sum(fmr[i][0] for i in members) / len(members) / 255.0
        metal = sum(fmr[i][1] for i in members) / len(members) / 255.0
        path = f"{args.out_prefix}-k{ki}.obj"
        used = sorted({v for i in members for v in faces[i]})
        remap = {v: n for n, v in enumerate(used)}
        with open(path, "w") as f:
            f.write(f"# cluster {ki} de {args.glb}\n")
            for v in used:
                f.write(f"v {pos[v][0]:.6f} {pos[v][1]:.6f} {pos[v][2]:.6f}\n")
            for v in used:
                f.write(f"vn {nrm[v][0]:.6f} {nrm[v][1]:.6f} {nrm[v][2]:.6f}\n")
            for i in members:
                a, b, c = faces[i]
                f.write(f"f {remap[a]+1}//{remap[a]+1} {remap[b]+1}//{remap[b]+1} "
                        f"{remap[c]+1}//{remap[c]+1}\n")
        print(f"k{ki}: {len(members):6d} tris  sRGB≈({ct[0]:.0f},{ct[1]:.0f},{ct[2]:.0f})  "
              f"albedo_lineal={lin}  rough={rough:.2f} metal={metal:.2f}  → {path}")


if __name__ == "__main__":
    main()
