# 21. Material conductor de microfacetas Beckmann con Fresnel complejo (η/κ)

Date: 2026-07-12
Status: Propuesta

## Context

La réplica del Proyecto 4 del curso IA7200-L (SPEC-R04) necesita conductores físicos
definidos por sus constantes ópticas complejas (η, κ) por canal RGB, con distribución
de microfacetas **Beckmann** y rugosidad α=0.3. El material `metal` existente es un
espejo RTOW con `fuzz` (delta perturbada, pdf 0 — deuda conocida) y SPEC-M02 pide
explícitamente GGX + Schlick F0 + VNDF: ninguno de los dos cubre este caso, y M02
prohíbe mezclarse con η/κ/Beckmann. Se necesita un material nuevo, separado y aditivo.

## Decision

`core/conductor_complex.hpp` (`ConductorComplex`), registrado como `conductor_complex`
en MaterialFactory (params `eta:[r,g,b]`, `kappa:[r,g,b]`, `alpha`; defaults = oro del
curso, α=0.3):

- **D Beckmann**: D(ωh) = exp(−tan²θh/α²)/(π α² cos⁴θh).
- **Smith G separable** con la aproximación racional de Beckmann (Walter 2007/PBRT):
  a = 1/(α tanθ); a<1.6 ⇒ (3.535a+2.181a²)/(1+2.276a+2.577a²); si no 1. G = G1(ωi)·G1(ωo).
- **Fresnel conductor exacto por canal** (forma a²+b² de PBRT §8.2, promedio de r⊥ y
  r∥), evaluado en cosθ = |ωi·ωh|. En θ=0 se reduce al valor analítico
  ((η−1)²+κ²)/((η+1)²+κ²) (test unitario contra el preset de oro).
- **BRDF** = F·G·D/(4|n·ωi||n·ωo|); recíproca por construcción (test de 1000 pares).
- **Muestreo de importancia de D**: θh = atan(√(−α² ln(1−ξ₁))), φ=2πξ₂;
  ωi = reflect(−ωo, ωh); pdf = D(ωh)(ωh·n)/(4|ωo·ωh|). Una muestra bajo el horizonte
  se ABSORBE (`scatter` falso), igual que el resto del código base.
- Convención ADR-0016: `eval()` devuelve solo f; `pdf()>0` ⇒ el material entra al
  NEE+MIS estándar del PathIntegrator sin tocarlo.

## Consequences

- Conductores medidos (oro, etc.) renderizables con luz puntual (ADR-0020) o de área;
  el highlight rugoso responde a α y el tinte a η/κ por canal (el oro refleja más en
  rojo que en azul, verificado en test).
- Absorber las muestras bajo el horizonte pierde algo de energía en incidencias
  rasantes (sesgo pequeño estándar del muestreo de D sin VNDF); SPEC-M02 (VNDF) es la
  mejora futura para esto.
- No hay término de multiscattering (Beckmann single-scattering clásico): a α altas el
  material oscurece — irrelevante para α=0.3 de la réplica.
- `metal` y `conductor_complex` coexisten; ninguna escena previa cambia (aditivo,
  corpus byte-idéntico verificado).
