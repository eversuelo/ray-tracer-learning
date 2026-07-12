#!/usr/bin/env bash
set -e

echo "=== Formateando código ==="
if command -v clang-format &> /dev/null; then
    find src tests -name "*.cpp" -o -name "*.hpp" | xargs -r clang-format -i
else
    echo "clang-format no instalado, omitiendo..."
fi

echo "=== Configurando (Debug) ==="
cmake --preset debug

echo "=== Compilando (Debug) ==="
cmake --build --preset debug

echo "=== Ejecutando Tests ==="
ctest --preset debug --output-on-failure

echo "✅ Todo en verde."
