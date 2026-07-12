#!/usr/bin/env python3
"""gen-shaderball.py — shader ball clásico simplificado (SPEC-M01).

Sólido de revolución alrededor de +Y, apoyado en y=0:
  - esfera principal r=0.5 centrada en (0, 0.95, 0);
  - "cinturón" ecuatorial: la zona esférica entre 75° y 105° de latitud se
    sustituye por una banda cilíndrica inset (bisel visible en el ecuador);
  - transición cónica desde el casquete inferior recortado (135°) hasta la peana;
  - peana = dos discos apilados (r=0.42/h=0.06 y r=0.34/h=0.06).

Normales suaves (analíticas) en esfera/banda/cono; duras en la peana
(vértices duplicados por cara — el loader no promedia entre posiciones
distintas). Python 3 puro, sin numpy.

Uso: python3 tools/gen-shaderball.py [--segments 96] [--out scenes/assets/shaderball.obj]
"""
import argparse
import math

R = 0.5          # radio de la esfera principal
CY = 0.95        # centro de la esfera
BELT_A = 88.0    # latitud (grados desde el polo norte) donde empieza el cinturón
BELT_B = 108.0   # donde termina (banda ecuatorial inferior)
CUT = 145.0      # latitud del recorte inferior
CONE_R = 0.26    # radio donde el tallo aterriza en la peana
D1_R, D1_H = 0.42, 0.06   # disco inferior
D2_R, D2_H = 0.34, 0.06   # disco superior


def sphere_point(theta_deg):
    t = math.radians(theta_deg)
    return R * math.sin(t), CY + R * math.cos(t), math.sin(t), math.cos(t)  # r, y, nr, ny


def build_profile(seg):
    """Perfil [(r, y, nr, ny)] del polo norte a la base. Los cortes duros se
    modelan duplicando el punto con normales distintas."""
    lat_step = 90.0 / seg * 1.6  # ~1.5 grados con seg=96
    prof = []

    # Esfera superior: polo (fan aparte) hasta BELT_A.
    th = lat_step
    while th < BELT_A - 1e-6:
        prof.append(sphere_point(th))
        th += lat_step
    prof.append(sphere_point(BELT_A))

    # Cinturón: banda cilíndrica al radio de la cuerda (inset frente al ecuador).
    r_belt = R * math.sin(math.radians(BELT_A))
    _, y_a, _, _ = sphere_point(BELT_A)
    _, y_b, _, _ = sphere_point(BELT_B)
    n_band = max(4, int(seg / 12))
    for i in range(n_band + 1):
        y = y_a + (y_b - y_a) * i / n_band
        prof.append((r_belt, y, 1.0, 0.0))  # normal radial pura (cilindro)

    # Esfera inferior: BELT_B hasta el recorte CUT.
    th = BELT_B
    while th < CUT - 1e-6:
        prof.append(sphere_point(th))
        th += lat_step
    prof.append(sphere_point(CUT))

    # Cono de transición: del anillo del recorte a la peana (normales de cono).
    r_cut, y_cut, _, _ = sphere_point(CUT)
    y_top = D1_H + D2_H
    slant = math.hypot(r_cut - CONE_R, y_cut - y_top)
    nr, ny = (y_cut - y_top) / slant, (r_cut - CONE_R) / slant
    n_cone = max(4, int(seg / 12))
    for i in range(1, n_cone + 1):
        f = i / n_cone
        prof.append((r_cut + (CONE_R - r_cut) * f, y_cut + (y_top - y_cut) * f, nr, ny))

    # Peana (normales duras: cada cara duplica sus anillos).
    prof += [
        (CONE_R, y_top, 0.0, 1.0), (D2_R, y_top, 0.0, 1.0),      # cara superior disco 2
        (D2_R, y_top, 1.0, 0.0), (D2_R, D1_H, 1.0, 0.0),         # lateral disco 2
        (D2_R, D1_H, 0.0, 1.0), (D1_R, D1_H, 0.0, 1.0),          # cara superior disco 1
        (D1_R, D1_H, 1.0, 0.0), (D1_R, 0.0, 1.0, 0.0),           # lateral disco 1
        (D1_R, 0.0, 0.0, -1.0),                                   # borde de la base
    ]
    return prof


def main():
    ap = argparse.ArgumentParser(description="Genera el OBJ del shader ball")
    ap.add_argument("--segments", type=int, default=96, help="segmentos alrededor de Y")
    ap.add_argument("--out", default="scenes/assets/shaderball.obj")
    args = ap.parse_args()

    seg = args.segments
    prof = build_profile(seg)

    verts, norms, faces = [], [], []

    def ring(r, y, nr, ny):
        """Añade un anillo de `seg` vértices; devuelve el índice del primero."""
        base = len(verts)
        for k in range(seg):
            a = 2.0 * math.pi * k / seg
            c, s = math.cos(a), math.sin(a)
            verts.append((r * c, y, r * s))
            norms.append((nr * c, ny, nr * s))
        return base

    # Polo norte (fan).
    top = len(verts)
    verts.append((0.0, CY + R, 0.0))
    norms.append((0.0, 1.0, 0.0))
    first = ring(*prof[0])
    for k in range(seg):
        k2 = (k + 1) % seg
        faces.append((top, first + k2, first + k))  # CCW visto desde fuera (+Y)

    # Tiras de quads entre anillos consecutivos del perfil.
    prev = first
    for p in prof[1:]:
        cur = ring(*p)
        for k in range(seg):
            k2 = (k + 1) % seg
            faces.append((prev + k, prev + k2, cur + k2))
            faces.append((prev + k, cur + k2, cur + k))
        prev = cur

    # Base (fan, normal -Y). prof[-1] es el borde de la base con normal -Y.
    bottom = len(verts)
    verts.append((0.0, 0.0, 0.0))
    norms.append((0.0, -1.0, 0.0))
    for k in range(seg):
        k2 = (k + 1) % seg
        faces.append((bottom, prev + k, prev + k2))

    with open(args.out, "w") as f:
        f.write("# shader ball — generado por tools/gen-shaderball.py\n")
        f.write(f"# esfera r={R} en (0,{CY},0), cinturon {BELT_A}-{BELT_B} grados, "
                f"recorte {CUT} grados, peana {D1_R}/{D2_R}\n")
        for v in verts:
            f.write(f"v {v[0]:.6f} {v[1]:.6f} {v[2]:.6f}\n")
        for n in norms:
            f.write(f"vn {n[0]:.6f} {n[1]:.6f} {n[2]:.6f}\n")
        for (i, j, k) in faces:
            f.write(f"f {i+1}//{i+1} {j+1}//{j+1} {k+1}//{k+1}\n")

    top_y = CY + R
    print(f"{args.out}: {len(verts)} vértices, {len(faces)} triángulos, altura {top_y:.2f} m")


if __name__ == "__main__":
    main()
