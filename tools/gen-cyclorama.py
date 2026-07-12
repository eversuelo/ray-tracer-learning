#!/usr/bin/env python3
"""gen-cyclorama.py — ciclorama infinito de estudio (SPEC-M01).

Suelo plano de 12x8 m que curva (radio 1.5 m, 24 segmentos) hacia una pared
vertical de 5 m de alto. Extrusión en X de un perfil suelo→curva→pared con
normales analíticas suaves en la curva: es la pieza que da el degradado de
fondo del set de estudio. Python 3 puro (sin numpy).

Uso: python3 tools/gen-cyclorama.py [--out scenes/assets/cyclorama.obj]
"""
import argparse
import math


def main():
    ap = argparse.ArgumentParser(description="Genera el OBJ del ciclorama de estudio")
    ap.add_argument("--out", default="scenes/assets/cyclorama.obj")
    ap.add_argument("--curve-segments", type=int, default=24)
    args = ap.parse_args()

    width = 12.0     # ancho en X
    depth = 8.0      # fondo en Z (incluye la huella de la curva)
    wall_h = 5.0     # alto de la pared
    r = 1.5          # radio de la curva suelo→pared

    x0, x1 = -width / 2.0, width / 2.0
    z_front = depth / 2.0          # borde delantero del suelo
    z_wall = -depth / 2.0          # plano de la pared
    z_curve = z_wall + r           # donde el suelo empieza a curvar

    # Perfil (y, z) con su normal (ny, nz), del frente hacia la pared.
    profile = [(0.0, z_front, 1.0, 0.0), (0.0, z_curve, 1.0, 0.0)]
    # Curva: centro de curvatura en (y=r, z=z_curve); phi 0→90 grados.
    for i in range(1, args.curve_segments + 1):
        phi = (i / args.curve_segments) * (math.pi / 2.0)
        y = r - r * math.cos(phi)
        z = z_curve - r * math.sin(phi)
        # Normal hacia el interior del estudio (mezcla continua de +Y a +Z).
        profile.append((y, z, math.cos(phi), math.sin(phi)))
    profile.append((wall_h, z_wall, 0.0, 1.0))  # tope de la pared

    verts, norms, faces = [], [], []
    for (y, z, ny, nz) in profile:
        for x in (x0, x1):
            verts.append((x, y, z))
            norms.append((0.0, ny, nz))

    # Tira de quads entre filas consecutivas del perfil (2 vértices por fila).
    # Winding CCW visto desde el interior del estudio (+Z/+Y).
    for i in range(len(profile) - 1):
        a, b = 2 * i, 2 * i + 1          # fila i   (x0, x1)
        c, d = 2 * i + 2, 2 * i + 3      # fila i+1 (x0, x1)
        faces.append((a, b, d))
        faces.append((a, d, c))

    with open(args.out, "w") as f:
        f.write("# cyclorama de estudio — generado por tools/gen-cyclorama.py\n")
        f.write(f"# suelo {width}x{depth} m, curva r={r} m ({args.curve_segments} seg), pared {wall_h} m\n")
        for v in verts:
            f.write(f"v {v[0]:.6f} {v[1]:.6f} {v[2]:.6f}\n")
        for n in norms:
            f.write(f"vn {n[0]:.6f} {n[1]:.6f} {n[2]:.6f}\n")
        for (i, j, k) in faces:
            f.write(f"f {i+1}//{i+1} {j+1}//{j+1} {k+1}//{k+1}\n")

    print(f"{args.out}: {len(verts)} vértices, {len(faces)} triángulos")


if __name__ == "__main__":
    main()
