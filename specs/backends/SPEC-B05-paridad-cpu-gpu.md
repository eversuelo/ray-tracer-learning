# SPEC-B05 — Paridad CPU↔GPU: comparador de imágenes + tests/parity

## Meta

- **ID**: SPEC-B05 · **Ola**: 4 · **Fase roadmap**: F5 (cierre — sin esto F5 no está "completa")
- **Dependencias**: B02 (backend CPU con semillas), B04 (vk-compute)
- **ADRs relevantes**: 0016; invariante 4 (CPU = referencia) · **ADR nuevo: SÍ** (métrica y umbrales de paridad)
- **Toca código**: SÍ (`tools/` o `tests/parity/`, sin tocar backends) · **Rama sugerida**: `feat/b05-paridad` · **Tamaño**: medio (1 sesión)
- Hereda el gate de entorno de B03 (necesita GPU para ejecutar, no para compilar el comparador).

## Objetivo

Materializar el invariante 4 como test ejecutable: `tests/parity/` renderiza un corpus de escenas
en ambos backends y falla si la imagen GPU se aparta de la CPU más allá de un umbral perceptual.
A partir de aquí, "cambié una BSDF y olvidé el GLSL" se detecta solo.

## Requisitos

### Comparador

- Implementar **SSIM propio** (luminancia, ventana 8×8, sobre PPM/float lineal) como métrica
  primaria + **MAE sobre imagen 4× box-downsampled** como métrica secundaria (robusta al ruido
  MC de streams RNG distintos). FLIP (NVIDIA) queda como mejora futura — dilo en el ADR y deja
  la interfaz del comparador lista para enchufarlo.
- Herramienta CLI independiente: `tools/imgcmp.py` (Python puro, sin numpy — la máquina de
  referencia no lo tiene) o un binario C++ pequeño en `tools/` — tu decisión, al ADR. Entrada:
  dos imágenes + umbrales; salida: métricas + exit code.

### Corpus y umbrales (punto de partida; calibra y documenta)

| Escena | spp | SSIM mínimo | MAE máx (4× down, lineal) |
|---|---|---|---|
| cornell.json | 256 | 0.95 | 0.015 |
| E01 cornell-canonica | 256 | 0.95 | 0.015 |
| E02 barrido-materiales | 256 | 0.93 | 0.020 |
| E03 luminarias-mis | 256 | 0.93 | 0.020 |

(E02/E03 son más ruidosas por diseño; si tras calibrar los umbrales reales difieren, ajusta y
justifica EN EL ADR con los histogramas de al menos 3 corridas por escena.)

### Runner

- `tests/parity/run-parity.sh` (o target CMake `parity`): por cada escena del corpus renderiza
  `--backend cpu` y `--backend vk-compute` con la MISMA semilla y spp, compara, imprime tabla,
  exit ≠ 0 si algo falla. Cachea los renders CPU (son lentos) con clave (escena, seed, spp, hash
  del binario) — o al menos documenta cómo regenerarlos.

## Restricciones

- El comparador no puede depender del RNG: umbrales con margen para ruido entre streams
  distintos (por eso spp 256, no 16).
- No "arregles" diferencias tocando umbrales: si una escena falla por > 2× el umbral, es un bug
  de B04 — repórtalo como tal (con el diff visual) y no entregues umbral inflado.

## Entregables

1. Comparador (`tools/imgcmp.*`) con tests propios: (a) imagen vs sí misma → SSIM 1.0;
   (b) imagen vs versión +10 % brillo → falla; (c) dos renders CPU con semillas distintas del
   mismo escena/spp → PASA (el ruido no debe disparar falsos positivos).
2. `tests/parity/run-parity.sh` + corpus configurado.
3. ADR: métrica elegida, umbrales calibrados, política "cambio de BSDF exige ambos lados".
4. Reporte con la tabla de paridad completa (4 escenas × 2 métricas × tiempos).

## Aceptación y verificación

1. Tests del comparador (a/b/c) en verde.
2. Corrida completa del runner en verde en la máquina con GPU; salida legible (tabla).
3. **Test del test**: introduce deliberadamente un bug en el GLSL (p. ej. quita el |cosθ| del
   estimador — el bug real de la auditoría 2026-07-11), corre paridad → DEBE fallar; revierte.
   Documenta esta corrida en el reporte (es la evidencia de que el arnés detecta lo que existe
   para detectar).
4. Runner documentado en CLAUDE.md (§Comandos).

## Persistencia

- ADR obligatorio. AITL: umbrales calibrados + resultado del "test del test".
