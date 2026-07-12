# SPEC-I01 — UX de la sesión interactiva (controles, panel, captura)

## Meta

- **ID**: SPEC-I01 · **Ola**: 5 · **Fase roadmap**: F6 (cierre)
- **Dependencias**: B06 (viewer vk-rt funcionando)
- **ADRs relevantes**: el ADR de B06 · **ADR nuevo: NO** (UX incremental), salvo que cambies interfaces
- **Toca código**: SÍ (`src/backends/vk_rt/`, quizá `core::Film`) · **Rama sugerida**: `feat/i01-viewer-ux` · **Tamaño**: medio (1 sesión)
- Hereda el gate de entorno de B06.

## Objetivo

Convertir el viewer mínimo de B06 en una sesión de trabajo: navegar la escena con cámara
orbital/WASD, ajustar luz y exposición en vivo, y capturar el frame acumulado a PNG por la ruta
de `core::Film`. Es la capa que hace útiles las escenas de I02.

## Requisitos

### Controles de cámara

- **Órbita** (default): arrastre con botón izquierdo orbita alrededor de `look_at`; rueda =
  dolly; botón medio = pan. **WASD+QE** (vuelo) como modo alternativo, tecla `Tab` para alternar.
- Todo movimiento resetea la acumulación (ya existe de B06); el reset debe ser el único costo —
  nada de reconstruir TLAS por mover la cámara.
- `R` = volver a la cámara del JSON (pose inicial exacta).

### Panel ImGui

- Lecturas: ms/frame, FPS, spp acumulado, resolución, GPU, escena cargada.
- Controles en vivo:
  - **Intensidad de luces**: slider multiplicador global [0.1, 10] log-scale sobre la radiancia
    de los materiales emisivos → actualiza el SSBO de materiales (NO requiere rebuild de BLAS/TLAS;
    si tu layout de B04/B06 lo impide, ese es un hallazgo para el reporte).
  - **Exposición** (EV, post-acumulación, antes de sRGB) — es un ajuste de presentación, no toca
    la radiancia acumulada.
  - Selector de **presets de cámara** si la escena trae `camera_presets` (ver SPEC-I02).
- Cambiar intensidad de luz resetea acumulación; cambiar exposición NO (es post-proceso).

### Captura

- Tecla `F12` (y botón en el panel): baja la imagen acumulada (float lineal, promediada) de GPU,
  la entrega a `core::Film` y escribe `capturas/<escena>-<fecha>-<spp>spp.png` por la ruta de
  escritura existente (mismo tonemap/sRGB que offline — invariante 6). El overlay ImGui NO sale
  en la captura.

## Restricciones

- Invariantes 1 y 6. La escritura de archivo delega en core/film e infraestructura existente
  (tabla de responsabilidades de docs/02: vk_rt "no escribe archivos de imagen" — por eso delega).
- No añadas edición de escena general (mover objetos, cambiar materiales no emisivos): fuera de alcance.

## Entregables

1. Código de controles + panel + captura.
2. Actualización de B06/`docs` si añadiste teclas (tabla de atajos en `docs/` o `--help` de `view`).
3. Reporte con: captura F12 de cornell-canonica ≥ 1000 spp acumulados adjunta/en `capturas/`,
   y comparación de luminancia media captura vs `renders/cornell-canonica.png` offline.

## Aceptación y verificación

1. Órbita/vuelo/reset funcionan; `R` restaura la pose del JSON exacta (verificable: la imagen
   re-converge a la misma vista que el arranque).
2. Slider de luz: subir intensidad aclara la escena en vivo sin reconstruir aceleración
   (fluido, < 100 ms de hipo); FPS estable tras el cambio.
3. Exposición: mover el slider NO resetea la acumulación (el ruido no "salta").
4. **Round-trip de captura**: captura a ≥ 1000 spp de cornell-canonica vs render offline
   (`--backend cpu`, mismos parámetros de cámara): |Δ luminancia media| ≤ 0.02 y visualmente
   indistinguibles salvo ruido residual. Este es el criterio que ata el viewer a la referencia.
5. Sin validation errors durante una sesión de 5 minutos de uso continuo.

## Persistencia

- AITL: FPS con panel abierto/cerrado, y cualquier hallazgo de layout que impidió actualizar
  materiales sin rebuild (insumo para ADR futuro de escena dinámica).
