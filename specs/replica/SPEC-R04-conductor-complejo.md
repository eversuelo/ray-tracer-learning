# SPEC-R04 — Réplica P4: conductor Beckmann con Fresnel complejo + luz puntual

## Meta

- **ID**: SPEC-R04 · **Fase**: réplica ola R · **Depende de**: SPEC-R00
- **ADRs relevantes**: 0007 (materiales), 0016 (MIS), 0020. Produce **ADR-0021**.
- **Rama sugerida**: `feat/r04-conductor`
- **Fuente de datos**: presets η/κ y geometría provistos por el investigador (P4 del
  curso IA7200-L). NO confundir con SPEC-M02 (GGX + Schlick + VNDF): este material es
  Beckmann + Fresnel conductor exacto η/κ, separado y aditivo.

## Objetivo

Material `conductor_complex` en core: microfacetas **Beckmann** con **Fresnel conductor
exacto por canal RGB** (η, κ) y muestreo de importancia de D; render de la Cornell de
la réplica con dos conductores α=0.3 iluminados por una **luz puntual**.

## Requisitos

1. `core/conductor_complex.hpp`, registrado como `conductor_complex` en MaterialFactory:
   - **D Beckmann**: D(ωh) = exp(−tan²θh/α²)/(π·α²·cos⁴θh).
   - **Smith G1 racional de Beckmann**: a = 1/(α·tanθ);
     G1 = (3.535a + 2.181a²)/(1 + 2.276a + 2.577a²) si a < 1.6, si no 1; G = G1(ωi)·G1(ωo).
   - **Fresnel conductor exacto por canal** (promedio de r⊥ y r∥, forma PBRT con
     a²+b²); en incidencia normal F(0°) = ((η−1)²+κ²)/((η+1)²+κ²).
   - BRDF = F·G·D/(4·|n·ωi|·|n·ωo|).
   - **Muestreo de importancia de D**: θh = atan(√(−α²·ln(1−ξ₁))), φ = 2πξ₂;
     ωi = reflect(−ωo, ωh); pdf = D(ωh)·(ωh·n)/(4·|ωo·ωh|). Muestra bajo el
     horizonte ⇒ absorbida (scatter falso).
   - Params JSON: `{type:"conductor_complex", eta:[x,y,z], kappa:[x,y,z], alpha:0.3}`
     (defaults: oro, α=0.3).
2. Presets del curso: **oro** η(1.66058, 0.88143, 0.521467) κ(9.2282, 6.27077, 4.83803);
   **conductor 2** η(0.143245, 0.377423, 1.43919) κ(3.98479, 2.3847, 1.60434).
3. Escena `scenes/replica/r04-conductores.json`: cornell-esferas con las dos esferas
   r=16.5 como conductores α=0.3 (izq oro, der conductor 2) y la luz como
   **point_light** en (0, 24.3, 0) intensidad (2000, 2000, 2000) (sin esfera emisora).
4. Render `renders/replica/r04-conductores.png` (512 spp; path-mis o direct — reportar
   cuál y por qué).
5. Tests (`tests/unit/test_conductor.cpp`): reciprocidad eval(ωi,ωo)==eval(ωo,ωi) en
   1000 pares aleatorios; F(0°) del oro contra el valor analítico por canal.
6. ADR-0021 del material; CLAUDE.md → Estado actual.

## Restricciones

- Invariantes 1 (core puro), 2 (factory), 8 (ADR). No tocar PathIntegrator (corpus).

## Entregables

- Header nuevo + registro en factory + escena + render + tests + ADR-0021.

## Aceptación y verificación

1. Tests en verde (reciprocidad 1000 pares, F(0°) oro por canal).
2. Corpus byte-idéntico intacto (material nuevo = aditivo).
3. Render: highlights rugosos (α=0.3) con tinte dorado en la esfera izquierda; sombras
   duras (luz puntual, sin penumbra).

## Persistencia

- `claim_task SPEC-R04` / `publish_event task_done`.
