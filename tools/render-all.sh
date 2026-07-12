#!/usr/bin/env bash
# Renderiza todas las escenas de scenes/ a renders/<escena>.ppm y registra
# tiempos en renders/render-log.csv. Uso:
#   tools/render-all.sh [ruta_al_binario]
# Si no existe el binario, intenta compilarlo con g++ (sin cmake).
set -euo pipefail
cd "$(dirname "$0")/.."

RAYO="${1:-build/rayo}"
if [ ! -x "$RAYO" ]; then
    echo "Compilando $RAYO con g++..."
    mkdir -p build
    g++ -std=c++20 -O3 -DNDEBUG -Isrc -pthread -o "$RAYO" \
        src/cli/main.cpp src/scene_io/parser.cpp src/scene_io/obj_loader.cpp \
        src/core/film.cpp src/io/image_writer.cpp src/backends/cpu/cpu_renderer.cpp
fi

mkdir -p renders
CSV=renders/render-log.csv
[ -f "$CSV" ] || echo "fecha,escena,salida,segundos" > "$CSV"

for scene in scenes/*.json; do
    name=$(basename "$scene" .json)
    out="renders/${name}.ppm"
    echo "== $scene -> $out"
    start=$(date +%s)
    "$RAYO" render "$scene" -o "$out"
    secs=$(( $(date +%s) - start ))
    echo "$(date -Iseconds),$name,$out,$secs" >> "$CSV"
done

echo "Listo. Log en $CSV"
