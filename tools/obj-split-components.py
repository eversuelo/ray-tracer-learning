#!/usr/bin/env python3
"""obj-split-components.py — separa un OBJ en componentes conexos.

Para mallas de un solo material (p. ej. glTF aplanado) donde hay que asignar
materiales por pieza (vidrios, carrocería, llantas...). Suelda vértices por
posición (los seams de UV duplican vértices) y une triángulos que comparten
posición. Python 3 puro.

Uso:
  python3 tools/obj-split-components.py in.obj --stats           # solo listar
  python3 tools/obj-split-components.py in.obj -o prefix --top 8 # escribe
       prefix-00.obj .. prefix-07.obj (mayores por nº de tris) y
       prefix-rest.obj con todo lo demás.
"""
import argparse
import sys


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("input")
    ap.add_argument("-o", "--out-prefix", default=None)
    ap.add_argument("--top", type=int, default=8, help="componentes mayores a extraer")
    ap.add_argument("--stats", action="store_true", help="solo imprimir el listado")
    ap.add_argument("--weld", type=float, default=1e-5, help="tolerancia de soldadura")
    args = ap.parse_args()

    verts, norms, faces = [], [], []
    for line in open(args.input):
        t = line.split()
        if not t:
            continue
        if t[0] == "v":
            verts.append((float(t[1]), float(t[2]), float(t[3])))
        elif t[0] == "vn":
            norms.append(line.rstrip("\n"))
        elif t[0] == "f":
            idx = [int(tok.split("/")[0]) - 1 for tok in t[1:]]
            for k in range(1, len(idx) - 1):
                faces.append((idx[0], idx[k], idx[k + 1]))

    # Soldadura: posición cuantizada → id de grupo.
    q = 1.0 / args.weld
    weld = {}
    vgroup = []
    for v in verts:
        key = (round(v[0] * q), round(v[1] * q), round(v[2] * q))
        vgroup.append(weld.setdefault(key, len(weld)))

    # Union-find sobre grupos soldados.
    parent = list(range(len(weld)))

    def find(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a

    def union(a, b):
        ra, rb = find(a), find(b)
        if ra != rb:
            parent[rb] = ra

    for (a, b, c) in faces:
        union(vgroup[a], vgroup[b])
        union(vgroup[a], vgroup[c])

    comp_faces = {}
    for f in faces:
        root = find(vgroup[f[0]])
        comp_faces.setdefault(root, []).append(f)

    comps = sorted(comp_faces.values(), key=len, reverse=True)
    print(f"{len(comps)} componentes conexos, {len(faces)} triángulos totales")
    for i, cf in enumerate(comps[: max(args.top, 12)]):
        vs = {v for f in cf for v in f}
        mins = [min(verts[v][c] for v in vs) for c in range(3)]
        maxs = [max(verts[v][c] for v in vs) for c in range(3)]
        print(f"  comp {i:02d}: {len(cf):6d} tris  "
              f"y=[{mins[1]:+.3f},{maxs[1]:+.3f}] "
              f"x=[{mins[0]:+.3f},{maxs[0]:+.3f}] z=[{mins[2]:+.3f},{maxs[2]:+.3f}]")

    if args.stats or not args.out_prefix:
        return

    def write_obj(path, face_list):
        used = sorted({v for f in face_list for v in f})
        remap = {v: i for i, v in enumerate(used)}
        with open(path, "w") as f:
            f.write(f"# componente de {args.input}\n")
            for v in used:
                f.write(f"v {verts[v][0]:.6f} {verts[v][1]:.6f} {verts[v][2]:.6f}\n")
            has_n = len(norms) == len(verts)
            if has_n:
                for v in used:
                    f.write(norms[v] + "\n")
            for (a, b, c) in face_list:
                if has_n:
                    f.write(f"f {remap[a]+1}//{remap[a]+1} {remap[b]+1}//{remap[b]+1} "
                            f"{remap[c]+1}//{remap[c]+1}\n")
                else:
                    f.write(f"f {remap[a]+1} {remap[b]+1} {remap[c]+1}\n")
        print(f"  → {path} ({len(face_list)} tris)")

    for i, cf in enumerate(comps[: args.top]):
        write_obj(f"{args.out_prefix}-{i:02d}.obj", cf)
    rest = [f for cf in comps[args.top:] for f in cf]
    if rest:
        write_obj(f"{args.out_prefix}-rest.obj", rest)


if __name__ == "__main__":
    main()
