#!/usr/bin/env python3
"""gltf2obj.py — convierte glTF 2.0 (GLB binario o .gltf JSON) a OBJ (v/vn/f).

Puente hacia el loader OBJ del motor (SPEC-M01) mientras no exista loader
glTF nativo (cgltf está planeado "después" en CLAUDE.md). Extrae POSITION,
NORMAL e índices de todas las primitivas mode=4 (TRIANGLES), aplica las
transformaciones de nodo (matrix o TRS compuestas por el grafo de escena)
y escribe un OBJ con normales. Ignora texturas/materiales/skins/animación.
Python 3 puro (json, struct, base64) — sin dependencias.

Uso: python3 tools/gltf2obj.py entrada.gltf|.glb [-o salida.obj]
"""
import argparse
import base64
import json
import math
import os
import struct
import sys

COMP_FMT = {5120: "b", 5121: "B", 5122: "h", 5123: "H", 5125: "I", 5126: "f"}
COMP_SIZE = {5120: 1, 5121: 1, 5122: 2, 5123: 2, 5125: 4, 5126: 4}
TYPE_COUNT = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def load_gltf(path):
    """Devuelve (json_dict, [buffers_bytes])."""
    raw = open(path, "rb").read()
    if raw[:4] == b"glTF":  # GLB contenedor binario
        _, version, total = struct.unpack("<III", raw[:12])
        if version != 2:
            sys.exit(f"GLB versión {version} no soportada (solo 2)")
        off, jchunk, bchunk = 12, None, None
        while off < total:
            clen, ctype = struct.unpack("<II", raw[off:off + 8])
            payload = raw[off + 8:off + 8 + clen]
            if ctype == 0x4E4F534A:   # 'JSON'
                jchunk = payload
            elif ctype == 0x004E4942:  # 'BIN\0'
                bchunk = payload
            off += 8 + clen
        j = json.loads(jchunk)
        buffers = []
        for b in j.get("buffers", []):
            uri = b.get("uri")
            buffers.append(read_uri(uri, path) if uri else bchunk)
        return j, buffers

    j = json.loads(raw)
    return j, [read_uri(b["uri"], path) for b in j.get("buffers", [])]


def read_uri(uri, gltf_path):
    if uri.startswith("data:"):
        return base64.b64decode(uri.split(",", 1)[1])
    return open(os.path.join(os.path.dirname(gltf_path), uri), "rb").read()


def read_accessor(j, buffers, idx):
    """Devuelve una lista de tuplas (o escalares) con los datos del accessor."""
    acc = j["accessors"][idx]
    count = acc["count"]
    ncomp = TYPE_COUNT[acc["type"]]
    fmt = COMP_FMT[acc["componentType"]]
    csize = COMP_SIZE[acc["componentType"]]
    elem_size = ncomp * csize

    bv = j["bufferViews"][acc["bufferView"]]
    data = buffers[bv["buffer"]]
    base = bv.get("byteOffset", 0) + acc.get("byteOffset", 0)
    stride = bv.get("byteStride") or elem_size

    out = []
    for i in range(count):
        o = base + i * stride
        vals = struct.unpack_from("<" + fmt * ncomp, data, o)
        out.append(vals[0] if ncomp == 1 else vals)
    return out


def mat_mul(a, b):
    return [[sum(a[r][k] * b[k][c] for k in range(4)) for c in range(4)] for r in range(4)]


def node_matrix(node):
    if "matrix" in node:  # column-major en glTF
        m = node["matrix"]
        return [[m[c * 4 + r] for c in range(4)] for r in range(4)]
    t = node.get("translation", [0, 0, 0])
    q = node.get("rotation", [0, 0, 0, 1])  # x,y,z,w
    s = node.get("scale", [1, 1, 1])
    x, y, z, w = q
    rot = [
        [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
        [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
        [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)],
    ]
    m = [[rot[r][c] * s[c] for c in range(3)] + [t[r]] for r in range(3)]
    m.append([0.0, 0.0, 0.0, 1.0])
    return m


def transform_point(m, p):
    return tuple(m[r][0] * p[0] + m[r][1] * p[1] + m[r][2] * p[2] + m[r][3] for r in range(3))


def transform_dir(m, v):
    # Suficiente para rotación+escala uniforme (el caso típico de props
    # estáticos); con escala no uniforme la normal exacta pediría la inversa
    # transpuesta — se renormaliza igual al escribir.
    return tuple(m[r][0] * v[0] + m[r][1] * v[1] + m[r][2] * v[2] for r in range(3))


def main():
    ap = argparse.ArgumentParser(description="glTF/GLB → OBJ (POSITION/NORMAL/indices)")
    ap.add_argument("input")
    ap.add_argument("-o", "--out", default=None)
    args = ap.parse_args()
    out_path = args.out or os.path.splitext(args.input)[0] + ".obj"

    j, buffers = load_gltf(args.input)

    # Recorre el grafo de nodos componiendo transformaciones.
    scene = j.get("scenes", [{}])[j.get("scene", 0)]
    ident = [[1.0 if r == c else 0.0 for c in range(4)] for r in range(4)]
    stack = [(n, ident) for n in scene.get("nodes", [])]
    instances = []  # (mesh_index, matrix)
    while stack:
        ni, parent = stack.pop()
        node = j["nodes"][ni]
        m = mat_mul(parent, node_matrix(node))
        if "mesh" in node:
            instances.append((node["mesh"], m))
        for child in node.get("children", []):
            stack.append((child, m))
    if not instances:  # glTF sin escena/nodos: todas las mallas en identidad
        instances = [(i, ident) for i in range(len(j.get("meshes", [])))]

    verts, norms, faces = [], [], []
    skipped = 0
    for mesh_idx, m in instances:
        mesh = j["meshes"][mesh_idx]
        for prim in mesh.get("primitives", []):
            if prim.get("mode", 4) != 4:
                skipped += 1
                continue
            attrs = prim["attributes"]
            pos = read_accessor(j, buffers, attrs["POSITION"])
            nrm = read_accessor(j, buffers, attrs["NORMAL"]) if "NORMAL" in attrs else None
            if "indices" in prim:
                idx = read_accessor(j, buffers, prim["indices"])
            else:
                idx = list(range(len(pos)))

            base = len(verts)
            for k, p in enumerate(pos):
                verts.append(transform_point(m, p))
                if nrm:
                    n = transform_dir(m, nrm[k])
                    ln = math.sqrt(sum(c * c for c in n)) or 1.0
                    norms.append(tuple(c / ln for c in n))
            for t in range(0, len(idx) - 2, 3):
                faces.append((base + idx[t], base + idx[t + 1], base + idx[t + 2]))

    if not faces:
        sys.exit("el glTF no contiene primitivas TRIANGLES")

    mins = [min(v[c] for v in verts) for c in range(3)]
    maxs = [max(v[c] for v in verts) for c in range(3)]

    with open(out_path, "w") as f:
        f.write(f"# convertido de {os.path.basename(args.input)} por tools/gltf2obj.py\n")
        for v in verts:
            f.write(f"v {v[0]:.6f} {v[1]:.6f} {v[2]:.6f}\n")
        for n in norms:
            f.write(f"vn {n[0]:.6f} {n[1]:.6f} {n[2]:.6f}\n")
        has_n = len(norms) == len(verts)
        for (a, b, c) in faces:
            if has_n:
                f.write(f"f {a+1}//{a+1} {b+1}//{b+1} {c+1}//{c+1}\n")
            else:
                f.write(f"f {a+1} {b+1} {c+1}\n")

    if skipped:
        print(f"WARN: {skipped} primitivas no-TRIANGLES omitidas", file=sys.stderr)
    print(f"{out_path}: {len(verts)} vértices, {len(faces)} triángulos")
    print(f"bounds min=({mins[0]:.3f},{mins[1]:.3f},{mins[2]:.3f}) "
          f"max=({maxs[0]:.3f},{maxs[1]:.3f},{maxs[2]:.3f})")


if __name__ == "__main__":
    main()
