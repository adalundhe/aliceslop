# OrraMetal Physics & Optics Manual — Surface Liquids, Porous Seepage, Chemical Aging & Spectral Optics

> **Document Class:** AAA Studio Reference Manual & Shared CPU/GPU ABI Specification  
> **Scope:** `SpectralOptics`, `LiquidSpecies`, `PhysicalFieldBus`, `SurfaceLiquidField`, and Wave B Optical Coupling (`SubstrateMaterial`, `StratifiedInterior`, `ThermomechanicalPhase`, `WeatheringField`, `AaaShadingModels`, `HybridReflections`, `SpectralCaustics`, `SoftCachedShadows`, `LightStudio`)  
> **Target Platform:** Apple Silicon M5 Max (40-Core Metal 3.1 GPU, 18-Core ARM64 CPU, Unified Memory)  
> **Source Roots:** `OrraMetal/Engine/{Color,Core,Physics/Thermo,Physics/Fluids/Frontier,Materials,Render}/` & `OrraMetal/Engine/Config/`

---

## Table of Contents

1. [System Overview & Single-Source-of-Truth Architecture](#1-system-overview--single-source-of-truth-architecture)
2. [`SpectralOptics.h` — Unified CPU/Metal Wave-Optics, Absorption, Wetting & Blood Aging](#2-spectralopticsh--unified-cpumetal-wave-optics-absorption-wetting--blood-aging)
3. [`LiquidSpecies` — 14 Calibrated Fluid Species, Carreau–Yasuda Rheology & Unbounded Catalog](#3-liquidspecies--14-calibrated-fluid-species-carreauyasuda-rheology--unbounded-catalog)
4. [`PhysicalFieldBus` — 6-Port Zero-Allocation Coupling Bus & Emergent Synergies](#4-physicalfieldbus--6-port-zero-allocation-coupling-bus--emergent-synergies)
5. [`SurfaceLiquidField` — 32 B/Cell 4-Pass Thin-Film, Porous Seepage, Drying & Optics Engine](#5-surfaceliquidfield--32-bcell-4-pass-thin-film-porous-seepage-drying--optics-engine)
6. [Wave B Cross-Pipeline Coupling — Materials, Visuals, Reflections, Caustics, Shadows & LightStudio](#6-wave-b-cross-pipeline-coupling--materials-visuals-reflections-caustics-shadows--lightstudio)
7. [Complete Mirrored JSON Configuration Reference](#7-complete-mirrored-json-configuration-reference)
8. [Copy-Paste C++20 & Metal Integration Examples](#8-copy-paste-c20--metal-integration-examples)
9. [Live Apple M5 Max Verification Scorecard](#9-live-apple-m5-max-verification-scorecard)
10. [Related Engine Manuals](#10-related-engine-manuals)

---

## 1. System Overview & Single-Source-of-Truth Architecture

OrraMetal unifies surface liquid physics, porous capillarity, chemical aging, and spectral light transport behind **four foundational layers** that compile identically as C++20 (ARM64 CPU reference) and Metal 3.1 Shading Language (GPU compute and fragment shaders):

1. **Spectral Optics Kernel (`Engine/Color/SpectralOptics.h`):** Single source of truth for dielectric Fresnel, 2-term Sellmeier and Fraunhofer-calibrated Cauchy/Abbe dispersion, exact complex-amplitude Airy multi-beam thin-film interference, 3-harmonic Belcour–Barla Fourier interference, Beer–Lambert volumetric and Snell-refracted two-way film transmittance, Kubelka–Munk opaque/porous stain mixing, Stern/Lekner–Dorf + Twomey porous wet darkening, and Bremmer et al. (2011) biphasic hemoglobin oxidation + Avrami fibrin gelation.
2. **Multi-Species Fluid Chemistry & Rheology (`Engine/Physics/Thermo/LiquidSpecies.{h,hpp}`):** Exact **192-byte** (`alignas(16)`) `LiquidSpeciesGpu` POD with **14 calibrated built-in species**, Carreau–Yasuda shear-thinning + Arrhenius temperature scaling + percolation coagulation divergence, Herschel–Bulkley/Bingham yield stress, and an unbounded runtime `LiquidSpeciesCatalog` with zero-steady-state-allocation Metal shared buffer sync.
3. **6-Port Physical Field Bus (`Engine/Core/PhysicalFieldBus.{h,hpp}`):** Zero-allocation decoupling hub connecting fluid, blast, thermal, substrate, geometry/SDF, and spectral illuminant producers to rendering, materials, acoustics, and AI consumers via wait-free epoch-tagged MPSC event rings and opaque non-owning GPU handle views.
4. **3D Surface Liquid & Seepage Field (`Engine/Physics/Fluids/Frontier/SurfaceLiquidField.{h,hpp,metal}`):** Exact **32-byte/cell** 4-pass solver (`Transport -> Seepage -> DryAge -> ResolveOptics`) modeling gravity/wind/pinning rivulets, anisotropic van Genuchten–Darcy imbibition and wicking, chromatographic retardation ($R_f$), Penman evaporation, Deegan coffee-ring outflow, halite efflorescence, acid pit-etching, and per-cell spectral optical/friction resolve.

### 1.1 Cross-System Ownership & ABI Footprint

| Layer | Live Source Files | Namespace | Primary GPU POD / ABI Size | Zero-Alloc Steady State |
|---|---|---|---|---|
| **Spectral Optics** | `Engine/Color/SpectralOptics.h` | `engine::color::optics` | `HemoglobinFractions` (`16 B`) | Pure header-only inline math |
| **Liquid Species** | `Engine/Physics/Thermo/LiquidSpecies.{h,hpp}`<br>`Engine/Config/Physics/Thermo/liquid_species_config.json` | `engine::physics::thermo` | `LiquidSpeciesGpu` (`192 B`, `alignas(16)`) | `O(1)` lookup; `syncGpuBuffer` zero-alloc once sized |
| **Physical Field Bus** | `Engine/Core/PhysicalFieldBus.{h,hpp}`<br>`Engine/Config/Core/physical_field_bus_config.json` | `engine::core::fields` | 7 PODs (`24 B`–`48 B`), `128 B` cache-line rings | `push`/`drain`/`beginFrame` = `0` heap allocs |
| **Surface Liquid Field** | `Engine/Physics/Fluids/Frontier/SurfaceLiquidField.{h,hpp,metal}`<br>`Engine/Config/Physics/Fluids/Frontier/surface_liquid_field_config.json` | `engine::physics::fluids::frontier` | `SurfaceLiquidCell` (`32 B`), `PorousSubstrateDesc` (`64 B`), `SurfaceCellGeometry` (`16 B`), `SurfaceCellForcing` (`16 B`), `SurfaceLiquidOpticalState` (`48 B`), `SurfaceLiquidSimParams` (`128 B`) | Double-buffered ping-pong; `0` heap allocs during `stepCpu` / `encodeSubstep` |
| **Wave B Consumers** | `Engine/Materials/{SubstrateMaterial,WeatheringField}.h`, `Engine/Materials/Frontier/{StratifiedInterior,ThermomechanicalPhase}.h`, `Engine/Render/{Visuals/AaaShadingModels,Visuals/HybridReflections,Lighting/SpectralCaustics,Lighting/SoftCachedShadows}.h`, `Engine/Render/Lighting/LightStudio.hpp` | `engine::materials`, `engine::render::visuals`, `engine::render::lighting` | `GpuLiquidStainRecord` (`64 B`), `AaaSurfaceLiquidDecayState` (`96 B`), `ThermoChemicalPhaseState` (`32 B`), `StratifiedSeepageDecayEval` (`64 B`) | Opt-in sidebands (`0 B` overhead for dry/clean surfaces) |

---

## 2. `SpectralOptics.h` — Unified CPU/Metal Wave-Optics, Absorption, Wetting & Blood Aging

**Header:** `OrraMetal/Engine/Color/SpectralOptics.h` (`engine::color::optics`)  
**Verification Harness:** `OrraMetal/tests/LiquidSpeciesAndOpticsTest.mm`

Every downstream shader and material evaluator calls `SpectralOptics.h` directly rather than maintaining local Fresnel, thin-film, or wet-darkening approximations. Visible spectral integration spans $[\lambda_{\min}, \lambda_{\max}] = [380, 780]\text{ nm}$ ($\Delta\lambda_{\text{span}} = 400\text{ nm}$).

### 2.1 Dielectric Fresnel & Optical Dispersion

- **`fresnelDielectricScalar(cosThetaI, n1, n2)`:** Exact unpolarized Fresnel reflectance $R_F = \frac{1}{2}(r_s^2 + r_p^2) \in [0, 1]$, returning $1.0$ immediately when $\sin^2\theta_t = (n_1 / n_2)^2(1 - \cos^2\theta_i) \ge 1$ (total internal reflection).
- **`evalSellmeierIor(lambdaNm, B1, C1Um2, B2, C2Um2)`:** Two-term Sellmeier dispersion across $[380, 780]\text{ nm}$ ($\lambda_{\mu\text{m}} = 10^{-3}\lambda_{\text{nm}}$) with pole guards $|l^2 - C_k| \ge 10^{-5}$:
  $$n(\lambda) = \sqrt{\max\!\left(1,\, 1 + \frac{B_1 \lambda_{\mu\text{m}}^2}{\lambda_{\mu\text{m}}^2 - C_1} + \frac{B_2 \lambda_{\mu\text{m}}^2}{\lambda_{\mu\text{m}}^2 - C_2}\right)}$$
- **`evalCauchyIor(lambdaNm, ior589, abbeNumber)`:** Two-term Cauchy dispersion calibrated exactly to Fraunhofer lines $F = 486.1327\text{ nm}$, Na $D = 589.29\text{ nm}$ ($1/\lambda_D^2 = 2.8796658\ \mu\text{m}^{-2}$), and $C = 656.2725\text{ nm}$ ($\Delta(1/\lambda^2) = 1/\lambda_F^2 - 1/\lambda_C^2 = 1.9096298\ \mu\text{m}^{-2}$):
  $$B_{\text{Cauchy}} = \frac{n_D - 1}{V_d \cdot 1.9096298}, \qquad n(\lambda) = \max\!\left(1,\, n_D + B_{\text{Cauchy}}\left(\frac{1}{\lambda_{\mu\text{m}}^2} - 2.8796658\right)\right)$$
  Returns $n_D$ directly if $n_D \le 1.0001$ or $V_d \le 0$ (clamps active $V_d \ge 5.0$).

### 2.2 Airy Multi-Beam Thin-Film Interference & Belcour–Barla Fourier Model

- **`evalAiryReflectanceWavelength(lambdaNm, cosTheta0, thicknessNm, n0, n1, n2, k2)`:** Exact complex-amplitude Airy summation for ambient $n_0 \to$ lossless dielectric film $(n_1, d_{\text{nm}}) \to$ complex substrate $\tilde{n}_2 = n_2 + i k_2$. With refracted film cosine $c_1 = \sqrt{1 - (n_0/n_1)^2\sin^2\theta_0}$, complex substrate angle product $\tilde{n}_2 c_2 = \sqrt{\tilde{n}_2^2 - n_0^2 \sin^2\theta_0}$ ($\operatorname{Re} \ge 0$), and round-trip phase $\delta = \frac{4\pi n_1 d_{\text{nm}} c_1}{\lambda_{\text{nm}}}$:
  $$R_p = \left|\frac{r_{01,p} + \tilde{r}_{12,p} e^{i\delta}}{1 + r_{01,p}\tilde{r}_{12,p} e^{i\delta}}\right|^2, \qquad R_s = \left|\frac{r_{01,s} + \tilde{r}_{12,s} e^{i\delta}}{1 + r_{01,s}\tilde{r}_{12,s} e^{i\delta}}\right|^2, \qquad R(\lambda) = \frac{1}{2}(R_s + R_p)$$
  At $d_{\text{nm}} = 0$, this reduces identically to the bare $n_0 \to \tilde{n}_2$ Fresnel reflectance.
- **`evalAiryThinFilmRgb(cosTheta0, thicknessNm, n0, n1, n2, k2)`:** 16-point midpoint spectral quadrature (`kOpticsAiryQuadratureBins = 16`, $\Delta\lambda = 25\text{ nm}$) weighted by Wyman–Sloan–Shirley (JCGT 2013) analytic CIE 1931 2° CMFs, normalized by exact 16-point Riemann sums (`kOpticsCie16IntX = 106.63795844`, `Y = 106.90808311`, `Z = 105.64308841`) so flat $R(\lambda) \equiv 1$ maps to equal-energy $\text{XYZ}_E = (1,1,1)$ and D65 linear Rec.709 / sRGB $(1,1,1)$.
- **`evalBelcourBarlaThinFilmRgb(cosTheta0, thicknessNm, iorFilm, baseF0)`:** 3-harmonic analytical Fourier approximation (Belcour & Barla, SIGGRAPH 2017) using Gaussian-windowed CIE XYZ spectral sensitivities (`belcourSensitivityXyzE`) evaluated per RGB channel from scalar `baseF0`. Falls back to Schlick Fresnel when $d_{\text{nm}} \le 10^{-3}\text{ nm}$.

### 2.3 Beer–Lambert Absorption, Kubelka–Munk Staining & Lekner–Dorf Wet Darkening

- **Beer–Lambert Volumetric & Two-Way Film Transmittance:**
  - `evalBeerLambertTransmittance(sigmaAMPerM, pathLengthM)`:
    $$\mathbf{T} = \exp\!\left(-\max(0, \boldsymbol{\sigma}_a)\,\max(0, d)\right) \in (0, 1]^3$$
  - `evalTwoWayFilmTransmittance(sigmaAMPerM, thicknessM, cosThetaI, cosThetaO, nFilm)`: Computes exact Snell-refracted oblique cosines $\cos\theta_{t,i} = \sqrt{1 - (1 - \cos^2\theta_i)/n_{\text{film}}^2}$ and $\cos\theta_{t,o}$, giving two-way optical path $d_{\text{path}} = h\left(\frac{1}{\cos\theta_{t,i}} + \frac{1}{\cos\theta_{t,o}}\right)$ before calling `evalBeerLambertTransmittance`.
- **Kubelka–Munk Porous & Opaque Stain Optics:**
  - `kubelkaMunkReflectance(K, S)`: Rationalized conjugate preventing float32 catastrophic cancellation at large $x = K / \max(S, 10^{-6})$:
    $$R_\infty(K, S) = 1 + x - \sqrt{x^2 + 2x} = \frac{1}{1 + x + \sqrt{x^2 + 2x}} \in [0, 1]$$
  - `kubelkaMunkFromAlbedo(R)`: Exact inverse $K/S = \frac{(1 - R)^2}{2 \max(R, 10^{-4})}$.
  - `evalPorousStainAlbedo(drySubstrateAlbedo, stainK, stainS, stainConcentration, poreFill01, nLiquid, porosity01)`: Applies Duncan additive pigment mixing ($K_{\text{mix}} = K_{\text{sub}} + c K_{\text{stain}}$, $S_{\text{mix}} = 1 + c S_{\text{stain}}$) and then passes the stained dry albedo through `evalLeknerDorfWetAlbedo(..., 1.52f)`.
- **Stern (1964) / Lekner & Dorf (1988) + Twomey (1986) Wet Darkening:**
  - `evalLeknerDorfExternalReflection(nLiquid)`: Evaluates $R_e(n) = 2\int_0^1 R_F(\mu, 1 \to n)\,\mu\,d\mu$ to $< 10^{-7}$ error across $n \in [1.0, 2.5]$ via **8-point Gauss–Legendre quadrature** (`kOpticsGl8Nodes`, `kOpticsGl8Weights`).
  - `evalLeknerDorfInternalReflection(nLiquid)`: Exact Stern reciprocity diffuse internal TIR probability:
    $$R_i(n) = 1 - \frac{1 - R_e(n)}{n^2}$$
  - `evalLeknerDorfWetAlbedo(dryAlbedo, poreSaturation01, porosity01, nLiquid, substrateSolidIor)`: Combines Twomey refractive index-matching between pore liquid $n_L$ and substrate grain $n_S$:
    $$m_{\text{match}} = \operatorname{sat}\!\left(1 - \left(\frac{n_S - n_L}{\max(n_S - 1,\, 0.05)}\right)^2\right), \qquad \frac{K_{\text{wet}}}{S_{\text{wet}}} = \frac{K_{\text{dry}}}{S_{\text{dry}}}\left(1 + 2.2\,S_{\text{pore}}\,\phi\,m_{\text{match}}\right)$$
    with infinite-bounce diffuse TIR trapping:
    $$R_{\text{TIR}} = \frac{(1 - R_e)(1 - R_i)\,R_{\text{sub}}}{1 - R_i\,R_{\text{sub}}}, \qquad R_{\text{wet}} = \operatorname{mix}(R_{\text{dry}},\, R_{\text{TIR}},\, S_{\text{pore}})$$
    Mathematically enforces $0 \le R_{\text{wet}} \le R_{\text{dry}} \le 1$ per channel, naturally increases chroma saturation on colored materials, and makes oil ($n \approx 1.485$) darken stone/linen ($n_S \approx 1.54$) more strongly than water ($n = 1.333$).

### 2.4 Bremmer et al. (2011) Biphasic Hemoglobin Oxidation & Fibrin Coagulation

`evalHemoglobinAging(ageSec, tempC, relativeHumidity01)` returns `HemoglobinFractions` (`16 B`: `{hbo2, metHb, hemichrome, gelFrac}`) with exact mass conservation $\text{HbO}_2 + \text{met-Hb} + \text{HC} = 1$:

- **Temperature & Freeze Scaling** ($T_C \in [-20, 60]^\circ\text{C}$, $s_{\text{freeze}} = 0.05$ for $T_C < 0^\circ\text{C}$, else $1.0$):
  $$f_{\text{ox}} = s_{\text{freeze}} \exp\!\left(0.10296194\,(T_C - 22)\right) \quad (Q_{10}=2.8), \qquad f_{\text{denat}} = s_{\text{freeze}} \exp\!\left(0.06931472\,(T_C - 22)\right) \quad (Q_{10}=2.0)$$
- **Biphasic Oxidation Rates** ($t_{\text{hr}} = t_{\text{sec}} / 3600$):
  - Fast ($w_f = 0.52$, $k_{1f} = 0.35\,f_{\text{ox}}\text{ hr}^{-1}$) and slow ($w_s = 0.48$, $k_{1s} = 0.028\,f_{\text{ox}}\text{ hr}^{-1}$) $\text{HbO}_2 \to \text{met-Hb}$ rates (independent of relative humidity per Bremmer 2011).
  - Humidity-coupled $\text{met-Hb} \to \text{hemichrome}$ rate: $k_2 = 0.055\,f_{\text{denat}}\,(0.15 + 1.85\,\text{RH}^{1.5})\text{ hr}^{-1}$.
  - Closed-form Bateman kinetics (with exact degenerate limit $w k_1 t_{\text{hr}} e^{-k_1 t_{\text{hr}}}$ when $|k_2 - k_1| \le 10^{-5}$):
    $$f_{\text{HbO}_2} = w_f e^{-k_{1f}t_{\text{hr}}} + w_s e^{-k_{1s}t_{\text{hr}}}, \qquad f_{\text{met}} = \sum_{j \in \{f,s\}} w_j \frac{k_{1j}}{k_2 - k_{1j}}\left(e^{-k_{1j}t_{\text{hr}}} - e^{-k_2 t_{\text{hr}}}\right), \qquad f_{\text{HC}} = 1 - f_{\text{HbO}_2} - f_{\text{met}}$$
- **Avrami Fibrin Gelation** ($\sim 2\text{--}12\text{ min}$):
  $$f_{\text{clot}} = \operatorname{clamp}\!\left(0.20 + 0.80\,\operatorname{sat}\!\left(\frac{T_C + 5}{42}\right),\, 0.15,\, 1.15\right), \qquad \tau = \frac{t_{\text{sec}}\,f_{\text{clot}}}{300}, \qquad f_{\text{gel}} = 1 - e^{-\tau^2}$$
- **`evalHemoglobinSigmaRgb(f, hematocrit01)`:** Scales Prahl/Zijlstra/Bremmer band-integrated whole-blood absorption (`hScale = clamp(hct, 0.05, 0.85) / 0.45`):
  - $\text{HbO}_2$: $(320,\, 11500,\, 18500)\text{ m}^{-1}$ (bright arterial crimson)
  - $\text{met-Hb}$: $(3100,\, 8200,\, 15500)\text{ m}^{-1}$ ($\sim 10\times$ red surge $\to$ dark burgundy)
  - $\text{Hemichrome}$: $(6400,\, 12800,\, 19200)\text{ m}^{-1}$ (broadband dark brown / black crust)

---

## 3. `LiquidSpecies` — 14 Calibrated Fluid Species, Carreau–Yasuda Rheology & Unbounded Catalog

**Headers:** `OrraMetal/Engine/Physics/Thermo/LiquidSpecies.{h,hpp}` (`engine::physics::thermo`)  
**Config Mirror:** `OrraMetal/Engine/Config/Physics/Thermo/liquid_species_config.json`

### 3.1 `LiquidSpeciesGpu` Exact 192-Byte ABI Layout

`LiquidSpeciesGpu` is verified by `static_assert(sizeof(LiquidSpeciesGpu) == 192u)` and `static_assert(alignof(LiquidSpeciesGpu) == 16u)` across C++20 and Metal 3.1 (`std::is_trivially_copyable_v`):

| Block | Byte Offset | Fields | Physical Units / Range |
|---|---:|---|---|
| **0** | `0..15` | `uint32_t speciesId`, `uint32_t flags`, `float densityKgM3`, `float baseViscosityPaS` | ID, `LiquidSpeciesFlags`, $\text{kg/m}^3$, $\mu_\infty\ [\text{Pa}\cdot\text{s}]$ |
| **1** | `16..31` | `float zeroShearViscosityPaS`, `float yieldStressPa`, `float powerLawIndexN`, `float relaxationTimeSec` | $\mu_0\ [\text{Pa}\cdot\text{s}]$, $\tau_y\ [\text{Pa}]$, $n$, $\lambda\ [\text{s}]$ |
| **2** | `32..47` | `float surfaceTensionNm`, `float dSigmaDtNmK`, `float contactAngleAdvDeg`, `float contactAngleRecDeg` | $\sigma\ [\text{N/m}]$, $d\sigma/dT\ [\text{N/(m}\cdot\text{K)}]$, $\theta_{\text{adv}}, \theta_{\text{rec}}\ [^\circ]$ |
| **3** | `48..63` | `float vaporPressure20CPa`, `float volatilityScale`, `float boilingTempK`, `float freezingTempK` | $P_{\text{vap}}(20^\circ\text{C})\ [\text{Pa}]$, scale, $T_b, T_f\ [\text{K}]$ |
| **4** | `64..79` | `float ior589`, `float abbeNumber`, `float turbidityScatterM`, `float thinFilmMaxNm` | $n_D$, $V_d$, $\sigma_s\ [\text{m}^{-1}]$, $d_{\max}\ [\text{nm}]$ |
| **5** | `80..95` | `LsF4 absorptionFreshRgbLoad` (`offsetof == 80`) | `xyz` = fresh $\boldsymbol{\sigma}_a\ [\text{m}^{-1}]$, `w` = hematocrit / chromophore load $[0,1]$ |
| **6** | `96..111` | `LsF4 absorptionAgedRgbIor` | `xyz` = aged $\boldsymbol{\sigma}_a\ [\text{m}^{-1}]$, `w` = aged/cured IOR |
| **7** | `112..127` | `LsF4 stainKRgbSorption` | `xyz` = KM stain $K$, `w` = `sorptionAffinity01` $[0,1]$ |
| **8** | `128..143` | `LsF4 stainSRgbWashout` | `xyz` = KM stain $S$, `w` = `waterWashoutSolubility01` $[0,1]$ |
| **9** | `144..159` | `LsF4 driedCrustRgbRough` | `xyz` = dried crust RGB, `w` = dried crust roughness $[0,1]$ |
| **10** | `160..175` | `float chromaRetardationRf`, `float coagulationRatePerS`, `float oxidationRatePerHr`, `float viscosityActivationK` (`offsetof == 160`) | $R_f \in (0,1]$, $k_{\text{coag}}\ [\text{s}^{-1}]$, $k_{\text{ox}}\ [\text{hr}^{-1}]$, $E_a/R\ [\text{K}]$ |
| **11** | `176..191` | `float efflorescenceSoluteFrac`, `float desiccationShrinkage01`, `float corrosiveEtchRatePerHr`, `float coffeeRingAffinity01` | salt mass frac $[0,1]$, shrink $[0,1]$, etch $[\text{hr}^{-1}]$, coffee-ring $[0,1]$ |

**`LiquidSpeciesFlags` Bitmasks (and JSON `flags` tokens):**

| Bit | Enumerator | JSON Token | Behavior Activated |
|---:|---|---|---|
| `1<<0` | `kLiquidFlagNonNewtonian` | `"non_newtonian"` | Carreau–Yasuda shear-rate viscosity coupling |
| `1<<1` | `kLiquidFlagCoagulates` | `"coagulates"` | Percolation gelation viscosity divergence & yield-stress growth |
| `1<<2` | `kLiquidFlagHemoglobinAging` | `"hemoglobin_aging"` | Dispatches `evalSpeciesAgeOptics` to Bremmer biphasic hemoglobin kinetics |
| `1<<3` | `kLiquidFlagThinFilmIridescent` | `"thin_film_iridescent"` | Airy thin-film spectral iridescence (`evalAiryThinFilmRgb`) |
| `1<<4` | `kLiquidFlagEfflorescent` | `"efflorescent"` | Halite salt crystal crust deposition upon evaporation |
| `1<<5` | `kLiquidFlagDesiccationCracks` | `"desiccation_cracks"` | Shrinkage cracking on dried mud/ash/blood crusts |
| `1<<6` | `kLiquidFlagCorrosiveEtch` | `"corrosive_etch"` | Irreversible substrate micro-roughness & pit etching |
| `1<<7` | `kLiquidFlagHydrophobicOil` | `"hydrophobic_oil"` | Non-aqueous evaporation (RH-independent), oil slip & oil-on-water film |
| `1<<8` | `kLiquidFlagWashableSoluble` | `"washable_soluble"` | Enables water washout of dried stains & crust softening |
| `1<<9` | `kLiquidFlagOxidizesDark` | `"oxidizes_dark"` | Scales KM `stainK` upward as $\boldsymbol{\sigma}_a$ oxidizes |
| `1<<10` | `kLiquidFlagSolventDegreaser` | `"solvent_degreaser"` | Non-aqueous solvent evaporation (except soap) & degreasing washout |

### 3.2 Complete 14 Calibrated Built-In Liquid Species Table

All 14 presets are instantiated identically on CPU and Metal via `makeBuiltinLiquidSpecies(uint32_t kind)` (`kLiquidSpeciesBuiltinCount = 14`):

| ID | Enum / Catalog Name | $\rho$ ($\text{kg/m}^3$) | $\mu_\infty / \mu_0$ ($\text{Pa}\cdot\text{s}$) | $\tau_y$ ($\text{Pa}$) | $n$ / $\lambda$ (s) | $\sigma$ ($\text{N/m}$) | $\theta_{\text{adv}}/\theta_{\text{rec}}$ ($^\circ$) | $P_{\text{vap}}^{20^\circ\text{C}}$ (Pa) / Vol | $T_f / T_b$ (K) | $n_D$ / $V_d$ | Fresh $\boldsymbol{\sigma}_a$ ($\text{m}^{-1}$) | $R_f$ / Coffee-Ring | Active Flags / Special Mechanics |
|---:|---|---:|---|---:|---|---:|---|---|---|---|---|---|---|
| **0** | `FreshWater` (`fresh_water`) | `998.21` | `0.001002` / `0.001002` | `0` | `1.0` / `0` | `0.07274` | `38` / `18` | `2338.8` / `1.0` | `273.15` / `373.15` | `1.333` / `55.7` | `(0.35, 0.06, 0.015)` | `1.00` / `0.00` | `WashableSoluble`; IAPWS-95 $20^\circ\text{C}$ reference |
| **1** | `SeawaterBrine` (`seawater_brine`) | `1025.0` | `0.001076` / `0.001076` | `0` | `1.0` / `0` | `0.07350` | `40` / `20` | `2295.0` / `0.96` | `271.24` / `373.64` | `1.339` / `54.0` | `(0.42, 0.09, 0.04)` | `0.96` / `0.45` | `Efflorescent \| WashableSoluble`; `efflorSolute = 0.035`, aged IOR `1.544` (halite) |
| **2** | `ArterialBlood` (`arterial_blood`) | `1060.0` | `0.0035` / `0.0560` | `0.004` | `0.3568` / `3.313` | `0.0558` | `58` / `22` | `2280.0` / `0.88` | `272.6` / `373.5` | `1.390` / `48.0` | `(320, 11500, 18500)` | `0.28` / `0.62` | `NonNewtonian \| Coagulates \| HemoglobinAging \| DesiccationCracks \| OxidizesDark`; Cho & Kensey (1991), hct `0.45`, $k_{\text{coag}} = 0.00333\text{ s}^{-1}$ |
| **3** | `VenousBlood` (`venous_blood`) | `1060.0` | `0.0038` / `0.0620` | `0.005` | `0.3568` / `3.313` | `0.0558` | `58` / `22` | `2280.0` / `0.88` | `272.6` / `373.5` | `1.392` / `47.5` | `(1250, 10800, 17800)` | `0.26` / `0.62` | Same 5 flags as arterial; lower $O_2$ ($\sim 75\%$) raises fresh $\sigma_{a,R}=1250\text{ m}^{-1}$, hct `0.46` |
| **4** | `CrudeMotorOil` (`crude_motor_oil`) | `870.0` | `0.0850` / `0.0950` | `0` | `0.96` / `0.02` | `0.0310` | `18` / `6` | `1.5` / `0.001` | `240.0` / `580.0` | `1.485` / `38.0` | `(220, 420, 780)` | `0.88` / `0.15` | `ThinFilmIridescent \| HydrophobicOil`; `thinFilmMaxNm = 650`, $E_a/R = 3200\text{ K}$ |
| **5** | `RedWineTannin` (`red_wine_tannin`) | `992.0` | `0.0016` / `0.0016` | `0` | `1.0` / `0` | `0.0480` | `32` / `12` | `2850.0` / `1.18` | `267.5` / `365.0` | `1.344` / `52.0` | `(140, 1950, 1620)` | `0.45` / `0.82` | `OxidizesDark \| WashableSoluble`; $k_{\text{ox}} = 0.18\text{ hr}^{-1}$, strong coffee-ring `0.82` |
| **6** | `CoffeeTannin` (`coffee_tannin`) | `1004.0` | `0.00125` / `0.00125` | `0` | `1.0` / `0` | `0.0520` | `34` / `10` | `2330.0` / `1.0` | `273.15` / `373.15` | `1.338` / `53.5` | `(480, 1280, 2950)` | `0.52` / `0.95` | `OxidizesDark \| WashableSoluble`; peak coffee-ring affinity `0.95` |
| **7** | `IronGallInk` (`iron_gall_ink`) | `1035.0` | `0.0022` / `0.0024` | `0` | `0.98` / `0.01` | `0.0640` | `36` / `14` | `2300.0` / `0.95` | `273.15` / `373.15` | `1.348` / `50.0` | `(2400, 1950, 1200)` | `0.58` / `0.40` | `OxidizesDark`; Fe(II) blue-gray $\to$ Fe(III) jet-black `(14000, 14500, 15200)`, $k_{\text{ox}} = 0.42\text{ hr}^{-1}$, washout `0.06` |
| **8** | `MudSiltSlurry` (`mud_silt_slurry`) | `1580.0` | `0.120` / `1.800` | `6.50` | `0.42` / `1.50` | `0.0680` | `62` / `24` | `2200.0` / `0.78` | `273.15` / `373.15` | `1.365` / `46.0` | `(1800, 2600, 4100)` | `0.12` / `0.25` | `NonNewtonian \| DesiccationCracks \| WashableSoluble`; turbidity `2800 m^-1`, shrinkage `0.90` |
| **9** | `VolcanicAshSlurry` (`volcanic_ash_slurry`) | `1460.0` | `0.090` / `1.250` | `4.00` | `0.48` / `1.20` | `0.0690` | `60` / `26` | `2220.0` / `0.82` | `273.15` / `373.15` | `1.375` / `44.0` | `(1550, 1580, 1650)` | `0.16` / `0.22` | `NonNewtonian \| DesiccationCracks \| WashableSoluble`; turbidity `2400 m^-1`, shrinkage `0.72` |
| **10** | `PineResinSap` (`pine_resin_sap`) | `1070.0` | `2.500` / `8.500` | `0.80` | `0.78` / `2.50` | `0.0360` | `46` / `14` | `25.0` / `0.012` | `255.0` / `520.0` | `1.535` / `42.0` | `(45, 180, 680)` | `0.22` / `0.10` | `NonNewtonian \| Coagulates \| HydrophobicOil \| OxidizesDark`; polymerizes to glossy amber (`rough = 0.10`, IOR `1.545`), $E_a/R = 4500\text{ K}$ |
| **11** | `CorrosiveAcid` (`corrosive_acid`) | `1120.0` | `0.0018` / `0.0018` | `0` | `1.0` / `0` | `0.0680` | `28` / `10` | `1950.0` / `0.85` | `250.0` / `381.0` | `1.378` / `49.0` | `(28, 14, 65)` | `0.92` / `0.30` | `CorrosiveEtch \| WashableSoluble`; `corrosiveEtchRatePerHr = 0.85` |
| **12** | `EthanolSolvent` (`ethanol_solvent`) | `790.37` | `0.001186` / `0.001186` | `0` | `1.0` / `0` | `0.0223` | `14` / `5` | `5900.0` / `2.52` | `159.0` / `351.5` | `1.361` / `61.0` | `(0.18, 0.04, 0.02)` | `1.00` / `0.00` | `WashableSoluble \| SolventDegreaser`; DIPPR 101 / Andrade reference ($E_a/R = 1742\text{ K}$) |
| **13** | `SurfactantSoap` (`surfactant_soap`) | `1005.0` | `0.0014` / `0.0018` | `0` | `0.92` / `0.05` | `0.0280` | `16` / `5` | `2310.0` / `0.98` | `273.15` / `373.15` | `1.336` / `55.0` | `(0.40, 0.12, 0.06)` | `0.95` / `0.20` | `ThinFilmIridescent \| WashableSoluble \| SolventDegreaser`; `thinFilmMaxNm = 480` |

### 3.3 Rheology & Aging Evaluators

- **`evalEffectiveViscosityPaS(sp, shearRatePerS, gelFrac01, tempC)`:** Combines Carreau–Yasuda shear-thinning (when `kLiquidFlagNonNewtonian` and $\lambda > 0$), Arrhenius temperature scaling ($T_{\text{ref}} = 293.15\text{ K}$, argument clamped to $[-6, 6]$), and percolation gelation divergence (when `kLiquidFlagCoagulates`):
  $$\mu_{\text{shear}}(\dot\gamma) = \mu_\infty + (\mu_0 - \mu_\infty)\left(1 + (\lambda\dot\gamma)^2\right)^{\frac{n - 1}{2}}$$
  $$\mu_{\text{eff}}(\dot\gamma, g, T) = \mu_{\text{shear}}(\dot\gamma)\,\exp\!\left(E_T\!\left(\frac{1}{T} - \frac{1}{293.15}\right)\right)\cdot \frac{1}{\max(1 - 0.92\,g,\, 0.08)^2}$$
- **`evalYieldStressPa(sp, gelFrac01)`:** Adds polymer/fibrin coagulation yield stress when `kLiquidFlagCoagulates` is active:
  $$\tau_y(g) = \tau_{y,0} + (20 + 25\,\mu_0)\,g^2$$
- **`evalSpeciesAgeOptics(sp, ageSec, tempC, rh01, wetness01)`:** Returns `SpeciesAgeOptics` (`sigmaAMPerM`, `stainK`, `stainS`, `crustTintRgb`, `gelFrac01`, `oxidationFrac01`, `crustRoughness`, `effectiveIor`, `efflorescenceCover01`, `desiccationCrack01`, `corrosiveEtchDeltaRough`). Preserves venous blood's darker initial deoxy-Hb offset while converging to identical met-Hb/hemichrome states, adds halite `stainS` scattering ($+3.20 / +3.15 / +3.05$) upon drying, and scales `crustRoughness` with drying, gelation, desiccation cracking, and acid etching.
- **`LiquidSpeciesCatalog` (`LiquidSpecies.hpp`):** Preloads all 14 built-in species, supports **unbounded** custom species registration via `registerSpecies(name, desc)` or JSON `custom_species` (boundary-validated by `validateLiquidSpeciesGpu`), provides collision-safe `O(1)` lookup (`findIdByName`, `findByName`, `byId`), in-place `updateSpecies(id, desc)` with revision tracking (`cpuRevision()`), and zero-steady-state-allocation Metal shared-buffer upload (`syncGpuBuffer(device)`).

---

## 4. `PhysicalFieldBus` — 6-Port Zero-Allocation Coupling Bus & Emergent Synergies

**Headers:** `OrraMetal/Engine/Core/PhysicalFieldBus.{h,hpp}` (`engine::core::fields`)  
**Config Mirror:** `OrraMetal/Engine/Config/Core/physical_field_bus_config.json`  
**Verification Harness:** `OrraMetal/tests/PhysicalFieldBusTest.mm`

`PhysicalFieldBus` eliminates direct cross-module dependencies between Physics, Materials, Rendering, Audio, and AI. When detached or disabled, every port allocates **0 heap bytes** and every synergy query short-circuits in **one branch**.

### 4.1 6-Port Architecture Diagram

```mermaid
flowchart LR
    subgraph Producers["Simulation & Lighting Producers"]
        VDB["SparseFluidVdb /\nCompressibleBlastField /\nAeroVortexField /\nApicFlipLiquid"]
        SLF["SurfaceLiquidField /\nCoupledOitGpuVfx /\nXpbdSoftBodyCloth"]
        THM["ThermomechanicalPhase /\nWeather / Combustion"]
        MAT["SubstrateMaterial /\nStratifiedInterior /\nWeatheringField"]
        GEO["World TLAS /\nMesh SDF Colliders"]
        LIT["LightStudio\n(Active Studio Lights)"]
    end

    subgraph Bus["PhysicalFieldBus (engine::core::fields)"]
        P1["Port 1: VelocityAndPressurePort\n(<=16 SampleFn + LockFreeMpscEventRing\nPressureImpulseEventGpu 32 B + 5 GPU slots)"]
        P2["Port 2: SurfaceDepositAndLiquidPort\n(<=16 SampleFn + LockFreeMpscEventRing\nSurfaceDepositEventGpu 32 B + 5 GPU slots)"]
        P3["Port 3: ThermalAndPhasePort\n(<=16 SampleFn + Ambient Defaults\n+ 3 GPU slots)"]
        P4["Port 4: PorousSubstratePort\n(<=16 SampleFn + <=16 FeedbackFn\n+ 3 GPU slots)"]
        P5["Port 5: UnifiedGeometryAndSdfPort\n(<=16 SdfFn + <=16 RaycastFn\n+ 2 GPU slots)"]
        P6["Port 6: SpectralIlluminantPort\n(Inline 32-light array, 0 allocs,\ndominant light tracking)"]
    end

    subgraph Consumers["Downstream Consumers & Inline Synergies"]
        PHY["Character Locomotion /\nDEM Granular Media\n(Footing Friction & Fisher-Rumpf Cohesion)"]
        REN["SubstrateMaterial /\nHybridReflections /\nSpectralCaustics"]
        AUD["SpatialAudio & Foley\n(5-Way Wet Foley Blend +\nHF Pore-Sealing Delta)"]
        AI["SensoryCortex AI\n(Age-Attenuated Olfactory &\nVisual Stain Trails)"]
    end

    VDB --> P1
    SLF --> P2
    THM --> P3
    MAT --> P4
    GEO --> P5
    LIT --> P6

    P1 --> SLF
    P1 --> PHY
    P2 --> SLF
    P2 --> REN
    P2 --> PHY
    P2 --> AUD
    P2 --> AI
    P3 --> SLF
    P3 --> MAT
    P4 --> SLF
    SLF -.->|"applySurfaceFeedback\n(acidEtch, char, stain)"| P4
    P5 --> VDB
    P5 --> SLF
    P6 --> REN
```

### 4.2 Shared POD ABI & Port Contracts

Every shared payload is verified `trivially_copyable` and `standard_layout` across C++20 and Metal 3.1:

| POD Struct | Exact Size | Port | Key Fields & Packing |
|---|---:|---|---|
| `PressureImpulseEventGpu` | `32 B` | Port 1 | `worldX/Y/Z`, `overpressurePa`, `impulseDirX/Y/Z`, `sourceAndFlags` (`[0..7]` `PressureImpulseSourceKind`, `[8..31]` `PressureImpulseFlags`) |
| `VelocityPressureSample` | `32 B` | Port 1 | `velX/Y/Z`, `overpressurePa`, `densityKgM3` (`1.2041`), `temperatureK` (`293.15`), `vorticityMagPerS`, `mediumFlags` (`kMediumGas` default) |
| `SurfaceDepositEventGpu` | `32 B` | Port 2 | `worldX/Y/Z`, `volumeMl`, `speciesAndFlags` (`[0..15]` `speciesId`, `[16..23]` `SurfaceDepositSourceKind`, `[24..31]` `SurfaceDepositFlags`), `impactSpeedMps`, `tempC` (`20.0`), `soluteConcentration01` |
| `SurfaceLiquidSample` | `48 B` | Port 2 | `filmThicknessMm`, `poreSaturation01`, `seepageDepthMm`, `ageSec`, `frictionMultiplier` (`1.0`), `acousticAbsorptionShift`, `scentVolatility01`, `visualTrailContrast01`, `primarySpeciesId`, `secondarySpeciesId`, `speciesMixFrac`, `surfaceFlags` |
| `ThermalSample` | `24 B` | Port 3 | `temperatureK` (`293.15`), `heatFluxWm2`, `relativeHumidity01` (`0.5`), `ambientWindMps` (`0.5`), `rainRateMmHr`, `thermalFlags` |
| `PorousSubstrateSample` | `32 B` | Port 4 | `porosity01`, `poreRadiusUm`, `permeabilityLog10M2` (`-18.0`), `anisotropyRatio` (`1.0`), `tangentDirX/Y`, `coatingBarrier01`, `baseContactAngleDeg` (`65.0`) |
| `SpectralIlluminantSample` | `32 B` | Port 6 | `illuminantId`, `cctKelvin` (`6504.0`), `tintDuv`, `intensityLux`, `dirX/Y/Z`, `flags` (`kIlluminantFlagDominant`, `Directional`, `CastsShadows`, `HasUvComponent`) |

**Multi-Producer Composition Rules & Concurrency Guarantees:**
- **Wait-Free Epoch-Tagged `LockFreeMpscEventRing<T>`:** `activeEpoch_`, `writeCursor_`, `frameDropped_`, and `totalDropped_` are each aligned to `kFieldBusCacheLineBytes = 128` bytes (Apple Silicon cache line) to eliminate false sharing. Producers claim slots via `writeCursor_.fetch_add(1)` and commit with `slotEpochs_[idx].store(epoch, release)`; `drain()` returns only the contiguous prefix whose epoch matches `activeEpoch_` (never exposing torn slots). `beginFrame()` advances the epoch in `O(1)`. Setting capacity to `0` with `strict_zero_alloc_steady_state = false` enables mutex-guarded dynamic overflow; otherwise steady-state executes **0 heap allocations**.
- **Strict C++ ODR GPU Views:** Internally, ports store opaque `void*` slots (`GpuHandleSlots<N>`) so class layout is bit-identical across `.cpp` and `.mm` translation units. Under `#ifdef __OBJC__`, free functions `setGpuView(...)` / `getGpuView(...)` bridge non-owning `id<MTLBuffer>`, `id<MTLTexture>`, and `id<MTLAccelerationStructure>` handles cleanly.
- **Superposition Semantics:** Port 1 sums velocities, overpressure, vorticity, and temperature deltas (`max` liquid density takes precedence over gas when `kMediumLiquid` is set). Port 2 sums `filmThicknessMm`, composes pore saturation via $1 - \prod(1 - S_i)$, takes minimum `frictionMultiplier` in $[0.05, 1.5]$, merges top-2 species by weight $w = h_{\text{mm}} + 0.5 S + 0.1 C_{\text{vis}} + 10^{-4}$, and computes mass-weighted age. Port 5 selects minimum `signedDistanceM` for SDFs and closest `distanceM` for raycasts.

### 4.3 Emergent Cross-System Synergy Helpers

All four helpers are pure inline C++20 functions (`0` allocations) also exposed as single-branch bus queries (`sampleEffectiveFootingFriction`, `sampleCapillaryCohesion`, `sampleAcousticWetFoley`, `sampleSensoryTrail`):

1. **Locomotion Footing Friction (`computeEffectiveFootingFriction(baseFriction, surf)`):** Models frozen ice ($\times 0.14$), sticky resin/tar ($\times 1.28$), fresh vs coagulated blood ($\frac{0.44 + 0.68\,f_{\text{coag}}}{1 + 0.35 h_{\text{mm}}}$ transitioning to $\times 1.18$ dried crust, $\times 1.06$ if cracked), hydrophobic oil ($1 - 0.68\,\text{clamp}(2 h_{\text{mm}} + 0.5 S, 0.2, 1)$), mud slurry ($\times 0.48$), hydroplaning water ($1 / (1 + 0.35 h_{\text{mm}})$, $\times 0.85$ in puddles), and damp pores ($1 - 0.15 S$), clamped to `[0.05, 1.5] * baseFriction`.
2. **Fisher–Rumpf Capillary Liquid-Bridge Cohesion (`computeCapillaryLiquidBridgeCohesion(surf, grainRadiusM)`):** Computes cohesive stress (Pa) for DEM wet sand/soil using species surface tension $\gamma$ (`0.0728` water, `0.076` brine, `0.056` blood, `0.030` oil, `0.045` resin/tar) and a normalized $\text{Beta}(0.75, 1.50)$ saturation envelope (`kInvPeakNorm = 4.18772191`) peaking at exact $S = 1/3$ and vanishing at $S = 0$, $S = 1$, frozen ice, or flooded puddles ($S \ge 0.98$):
   $$\sigma_{\text{cap}}(S, r_g) = \frac{3\gamma}{\max(r_g,\, 10^{-6})} \cdot \operatorname{clamp}\!\left(4.18772191\,S^{0.75}(1 - S)^{1.5},\, 0,\, 1\right)$$
3. **5-Way Wet Acoustic Foley Blend (`computeAcousticWetFoleyBlend(surf)`):** Computes normalized weights summing to `1.0`: `{dryWeight, dampWeight, splashWeight, stickyMudWeight, crunchyCrustWeight}` plus `highFreqAbsorptionDelta` $\in [-1, 1]$ capturing pore-sealing high-frequency acoustic reflection shifts.
4. **Olfactory & Visual Sensory Trail Emission (`computeSensoryTrailEmission(surf)`):** Maps `primarySpeciesId` and flags to `SmellChemicalClass` (`kSmellClassBlood = 1`, `OilHydrocarbon = 5`, `SaltBrine = 11`, `CorrosiveAcid = 12`, `FreshWater = 15`, `AromaticResin = 16`, etc.), attenuates scent intensity with age ($\tau = 7200\text{ s}$ for oil, $3600\text{ s}$ otherwise; $\times 0.35$ when coagulated), and computes persistent visual trail contrast decaying on a 48-hour ($\tau = 172800\text{ s}$) retention curve.

---

## 5. `SurfaceLiquidField` — 32 B/Cell 4-Pass Thin-Film, Porous Seepage, Drying & Optics Engine

**Files:** `OrraMetal/Engine/Physics/Fluids/Frontier/SurfaceLiquidField.h`, `SurfaceLiquidField.hpp`, `SurfaceLiquidField.metal` (`engine::physics::fluids::frontier`)  
**Config Mirror:** `OrraMetal/Engine/Config/Physics/Fluids/Frontier/surface_liquid_field_config.json`  
**Verification Harness:** `OrraMetal/tests/SurfaceLiquidFieldTest.mm`

### 5.1 Compact GPU ABI Layout & Memory Roofline vs UE 5.9

All core structures are 16-byte aligned for coalesced 128-bit GPU vector loads/stores:

| Struct | Exact Size | Alignment | Packed Field Breakdown |
|---|---:|---:|---|
| `SurfaceLiquidCell` | `32 B` | `16 B` | `hFilmM` (FP32), `hSubM` (FP32), `ageSec` (FP32 first-moment mean residence age), `soluteMassM` (FP32 $c\cdot h$), `speciesPack` (`[0..11]` primaryId `0..4094`, `[12..23]` secondaryId, `[24..31]` unorm8 mixFrac; `0xFFF` = none), `velPack` (2× IEEE FP16 tangent velocity), `residuePack0` (`[0..21]` unorm22 stain $\in [0, 8]$, `[22..31]` crust low 10b), `residuePack1` (`[0..10]` crust high 11b $\to$ unorm21 $[0,1]$, `[11..31]` unorm21 acidEtch $[0,1]$) |
| `PorousSubstrateDesc` | `64 B` | `16 B` | `substrateId`, `porosity01`, `poreRadiusM`, `maxPenetrationDepthM`, `permeabilityUM2`, `permeabilityVM2`, `vanGenuchtenAlphaPerM`, `vanGenuchtenN`, `baseContactAngleDeg`, `coatingBarrier01`, `acidReactivity01`, `clayShrinkSwell01`, `solidIor`, `baseRoughness01`, `baseFriction`, `sorptionMultiplier` |
| `SurfaceCellGeometry` | `16 B` | `16 B` | `dryAlbedoSubPack` (RGB8 + substrateId8), `tangentGravPack` (2× snorm16 $\pm 20\text{ m/s}^2$), `normalGrainPack` (snorm16 $g_n$ + unorm16 grainAngle $[0,2\pi)$), `elevMaskPack` (FP16 elevM + unorm8 porosityScale $[0,2]$ + uint8 `SurfaceCellGeomFlags`) |
| `SurfaceCellForcing` | `16 B` | `16 B` | `windTanUMps`, `windTanVMps`, `tempC`, `relativeHumidity01` |
| `SurfaceLiquidOpticalState` | `48 B` | `16 B` | `albedoR/G/B`, `clearcoatWeight01`, `iridescenceSpecR/G/B`, `roughness01`, `effectiveIor`, `meniscusSlopeU/V`, `frictionMultiplier` |
| `SurfaceLiquidSimParams` | `128 B` | `16 B` | Grid dims, species/substrate counts, `featureFlags`, `stepIndex`, `cellSizeM`/`invCellSizeM`, `dtS`, gravity, transport/seepage/evap/coffee-ring/etch/view params |

**Memory Footprint (`computeSurfaceLiquidMemoryFootprint`):**  
At the default `256 × 256` grid (`65,536` cells), double-buffered `SurfaceLiquidCell` (`4.0 MiB`) + `Geometry` (`1.0 MiB`) + `Forcing` (`1.0 MiB`) + `Optical` (`3.0 MiB`) + tables (`32 × 192 B + 16 × 64 B + 128 B = 7,296 B`) totals **`9.007 MiB`** — a **`14.2×` memory reduction** versus the `128 MiB` (`kUeSurfaceLiquidBaselineBytes`) UE 5.9 fluid surface + deferred wetness/stain decal atlas baseline.

### 5.2 4-Pass GPU Compute Pipeline Diagram

Each simulation frame runs `substeps_per_frame` (default `2`) ping-pong iterations of Passes 1–3, followed by Pass 4 once per frame to refresh `SurfaceLiquidOpticalState`:

```mermaid
flowchart TD
    BusIn["PhysicalFieldBus Inputs\nSurfaceDepositEventGpu + Wind/Thermal Forcing"] --> Upload["Upload / Ping-Pong Buffers\ncellsA / cellsB (32 B/cell), geom (16 B),\nforcing (16 B), species (192 B), substrates (64 B)"]

    Upload --> SubLoop["Per Substep (1 .. substeps_per_frame,\ndt <= max_substep_dt_s)"]

    SubLoop --> P1["Pass 1: surfaceLiquidTransportKernel\nTangential Gravity + Hydrostatic + Capillary + Wind Stress\nFurmidge Contact Pinning + Yield Stress Threshold\n2-Step Picard Carreau-Yasuda Viscosity & Nusselt Film Velocity\nConservative Donor-Cell CFL Cap (0.24) + Age & 2-Species Merge"]

    P1 --> Swap1["Swap Ping-Pong Buffer (activeIdx ^= 1)"]
    Swap1 --> P2["Pass 2: surfaceLiquidSeepageKernel\nVertical Laplace + van Genuchten + Hydrostatic Imbibition\nRotated Anisotropic Permeability Tensor (Harmonic Face Mean)\nLateral Mualem-van Genuchten Darcy Wicking\nChromatographic Solute Retardation (R_f)"]

    P2 --> Swap2["Swap Ping-Pong Buffer (activeIdx ^= 1)"]
    Swap2 --> P3["Pass 3: surfaceLiquidDryAgeKernel\nDeegan Coffee-Ring Radial Outflow (Edge Evap Boost)\nPenman Vapor-Pressure Deficit + Wind + Boiling Evap\nSolute Precipitation & Fiber Sorption + Soluble Washout\nAge Advance + Coagulation/Efflorescence/Desiccation + Acid Pit-Etch"]

    P3 --> Swap3["Swap Ping-Pong Buffer (activeIdx ^= 1)"]
    Swap3 --> NextSub{"More substeps?"}
    NextSub -->|Yes| SubLoop
    NextSub -->|No| P4["Pass 4: surfaceLiquidResolveOpticsKernel\nCentral-Difference Meniscus Slope (dh/du, dh/dv)\n2-Species evalSpeciesAgeOptics Blend\nKubelka-Munk Stain + Lekner-Dorf Wet Darkening\n2-Way Beer-Lambert + Turbid Back-Scatter + Crust Overlay\nAiry Thin-Film Iridescence / Dielectric Fresnel + Friction Mult"]

    P4 --> Out["SurfaceLiquidOpticalState (48 B/cell)\n+ PhysicalFieldBus Sample & Acid/Stain Feedback"]
```

### 5.3 Core Physics Equations Across the 4 Passes

1. **Pass 1 — Thin-Film & Rivulet Transport (`computeThinFilmFaceFlux`):**
   - Total driving shear stress across face $L \to R$ ($\text{Pa}$):
     $$\tau_{\text{drive}} = \rho h_f g_{\tan} - \rho h_f g_{\perp}\frac{\Delta(h + z_b)}{\Delta x} - s_{\text{cap}}\sigma h_f^2 \frac{\Delta h}{\Delta x^3} + \rho_{\text{air}} C_d |\mathbf{u}_{\text{wind}}| u_{\text{wind,axis}}$$
   - **Furmidge Contact-Angle Hysteresis Pinning** (`evalContactPinningStressPa`): Using capillary length $\ell_c = \sqrt{\sigma / (\rho g)}$ and substrate-biased advancing/receding angles:
     $$\tau_{\text{pin}} = s_{\text{pin}}\,\frac{\sigma}{2\ell_c}\,\max\!\left(0,\, \cos\theta_{\text{rec}} - \cos\theta_{\text{adv}}\right), \qquad \tau_{\text{thresh}} = \tau_{\text{pin}} + \tau_y(g)$$
   - Flow occurs only when $|\tau_{\text{drive}}| > \tau_{\text{thresh}}$ with $\tau_{\text{excess}} = \operatorname{sgn}(\tau_{\text{drive}})(|\tau_{\text{drive}}| - \tau_{\text{thresh}})$.
   - **Two-Step Picard Carreau–Yasuda + Nusselt Exponential Relaxation:** Evaluates $\mu_{\text{eff}}$ at previous shear rate $|\bar{v}|/h_{\text{eff}}$, updates $\dot\gamma_1 = \max(|\bar{v}|/h_{\text{eff}}, |\tau_{\text{excess}}|/\mu_{\text{eff}})$, recomputes $\mu_{\text{eff}}$, then integrates exactly toward Nusselt equilibrium velocity $u_{\text{eq}} = \operatorname{clamp}\!\left(\frac{h_{\text{eff}}\tau_{\text{excess}}}{3\mu_{\text{eff}}},\, \pm u_{\max}\right)$ with viscous rate $\omega_\nu = \frac{3\mu_{\text{eff}}}{\rho h_{\text{eff}}^2}$:
     $$u_{\text{face}} = u_{\text{eq}} + (v_{\text{prev}} - u_{\text{eq}})\,e^{-\omega_\nu \Delta t}, \qquad |\Delta V| \le 0.24\,h_{\text{donor}}$$
   - First-moment mean residence age $\tau_{\text{age}}$ and top-2 species (`mergeSpeciesPack`) are conserved across all four face inflows.

2. **Pass 2 — Anisotropic Porous Seepage & Chromatography (`computeVerticalImbibitionM`, `computePorousWickFaceFlux`):**
   - Effective porosity $\phi = \phi_0 \cdot s_\phi \cdot (1 - b_{\text{coat}})$ and subsurface pore storage capacity $h_{\text{sub,cap}} = \phi\,z_{\max}$.
   - Vertical imbibition driven by capillary pressure $P_{\text{cap}} = \min\!\left(\frac{2\sigma\cos\theta_{\text{eff}}}{r_{\text{pore}}},\, 8\frac{\rho g}{\alpha_{\text{VG}}}\right)(1 - S)^{1/n_{\text{VG}}}$ plus hydrostatic head $P_{\text{hydro}} = \rho g_\perp h_{\text{film}}$ through $k_{\text{vert}} = \sqrt{k_u k_v}$ over wetting depth $z_{\text{pen}} + z_{\text{init}}$.
   - Lateral wicking rotates substrate principal permeabilities $(k_u, k_v)$ by per-cell `grainAngleRad` ($k_x = k_u\cos^2\alpha + k_v\sin^2\alpha$, $k_y = k_u\sin^2\alpha + k_v\cos^2\alpha$), takes the harmonic face mean $k_{\text{face}} = \frac{2 k_L k_R}{k_L + k_R}$, applies Mualem–van Genuchten relative permeability $k_{\text{rel}}(S) = \operatorname{clamp}\!\left(0.18 S + \sqrt{S}(1 - (1 - S^{1/m})^m)^2,\, 0,\, 1\right)$ with $m = 1 - 1/n_{\text{VG}}$, and retards dissolved pigment/chromophore transport by effective chromatographic $R_f$:
     $$R_{f,\text{eff}} = \operatorname{clamp}\!\left(\frac{R_f}{\max(0.5 + 0.5\,m_{\text{sorp}},\, 0.5)},\, 0.04,\, 1.0\right), \qquad \Delta m_{\text{sol}} = R_{f,\text{eff}}\,c_{\text{donor}}\,\Delta V$$

3. **Pass 3 — Penman Drying, Deegan Coffee-Ring, Crust & Acid Etch (`computeCoffeeRingFaceFlux`, `evalSurfaceLiquidDryAgeCell`):**
   - Species evaporation rate (`evalSpeciesEvapRateMps`) scales Buck/Magnus water saturation vapor pressure $e_w(T_C) = 611.2 \exp\!\left(\frac{17.62\,T_C}{243.12 + T_C}\right)$ by $P_{\text{vap}}^{20^\circ\text{C}} / 2338.8$, ignores ambient RH for non-aqueous oils/solvents, boosts wind by $1 + 0.55 |\mathbf{u}_{\text{wind}}|$, and boosts superheat near $T_b - 2\text{ K}$.
   - Deegan pinned-rim capillary outflow sweeps film volume and solute from interior cells toward perimeter cells with higher `dryNeighborFrac` (and boosts rim evaporation by $1 + g_{\text{edge}}\,f_{\text{dry}}\,\text{affinity}$).
   - Solute above $c_{\max} = 3.0$ or bound by sorption ($k_{\text{sorb}} = \text{sorptionAffinity} \cdot m_{\text{sorp}} \cdot r_{\text{bind}}$) precipitates into quantized `unorm22` Kubelka–Munk `stainDeposit` (`[0, 8.0]`), conserving solute exactly against the quantized delta.
   - Irreversible acid pit-etching advances `acidEtch01` when `kLiquidFlagCorrosiveEtch` and `sub.acidReactivity01 > 0` with $Q_{10} = 2$ temperature dependence.

4. **Pass 4 — Spectral Optics & Friction Resolve (`evalSurfaceLiquidOpticalCell`):**
   - Blends `evalSpeciesAgeOptics` for primary + secondary species, applies Kubelka–Munk stain + Lekner–Dorf wet darkening, Snell two-way Beer–Lambert + turbid back-scatter, dried crust overlay, Airy thin-film iridescence (or dielectric Fresnel), viscosity/crust/desiccation roughness, meniscus slopes $(\partial h/\partial u, \partial h/\partial v)$, and species-aware `frictionMultiplier` $\in [0.05, 1.50]$.

### 5.4 `SurfaceLiquidField.metal` — Compute Kernel Roster, Threadgroup Sizing & Buffer Bindings

`OrraMetal/Engine/Physics/Fluids/Frontier/SurfaceLiquidField.metal` implements all four simulation and optical resolve passes as Metal 3.1 compute kernels compiled strictly (`-Wall -Werror`) from the merged source produced by `loadMergedSurfaceLiquidMetalSource(orraRoot)` (`SpectralOptics.h` + `LiquidSpecies.h` + `SurfaceLiquidField.h` + `SurfaceLiquidField.metal`).

- **Dispatch Geometry & Threadgroup Sizing (`SurfaceLiquidFieldGpuRunner::makeThreadgroup2D`):** Every kernel operates over a 2D compute grid `MTLSizeMake(cfg.gridDimX, cfg.gridDimY, 1)` indexed by `uint2 tid [[thread_position_in_grid]]` with bounds guard `tid.x >= p.dimX || tid.y >= p.dimY`. Threadgroup size adapts automatically to `(16, 16, 1)` (`256` threads/TG on Apple M5 Max) when `pso.maxTotalThreadsPerThreadgroup >= 256`, falling back to `(8, 8, 1)` otherwise.
- **Buffer & Texture Binding Architecture:** `SurfaceLiquidField.metal` uses **0 texture bindings** (pure 16-byte-aligned coalesced `MTLBuffer` compute in `MTLResourceStorageModeShared`, eliminating any texture-slot collisions with scene pipelines). All 7 persistent `MTLBuffer`s (`bufCells_[0..1]`, `bufGeom_`, `bufForcing_`, `bufOptical_`, `bufSpecies_`, `bufSubstrates_`) are allocated once in `SurfaceLiquidFieldGpuRunner::init()` with **0 steady-state CPU allocations** and **0 GPU VRAM growth**.

| Pass | Kernel in `SurfaceLiquidField.metal` | Threadgroup Size | Buffer Bindings (`[[buffer(0..6)]]`) | Texture Bindings | Ping-Pong / Write Behavior |
|---|---|---|---|---|---|
| **Pass 1** | `surfaceLiquidTransportKernel` | `(16, 16, 1)` (fallback `(8, 8, 1)`) | `0`: `cellsIn` (`SurfaceLiquidCell*`, `32 B`) · `1`: `cellsOut` (`SurfaceLiquidCell*`, write) · `2`: `geom` (`SurfaceCellGeometry*`, `16 B`) · `3`: `forcing` (`SurfaceCellForcing*`, `16 B`) · `4`: `species` (`LiquidSpeciesGpu*`, `192 B`) · `5`: `substrates` (`PorousSubstrateDesc*`, `64 B`) · `6`: `p` (`SurfaceLiquidSimParams`, `128 B` `setBytes`) | None (`0`) | Reads `bufCells_[activeIdx_]`, writes `bufCells_[1 - activeIdx_]`, then host flips `activeIdx_ ^= 1` |
| **Pass 2** | `surfaceLiquidSeepageKernel` | `(16, 16, 1)` (fallback `(8, 8, 1)`) | Identical `[[buffer(0..6)]]` (`cellsIn`, `cellsOut`, `geom`, `forcing`, `species`, `substrates`, `p`) | None (`0`) | Reads `bufCells_[activeIdx_]`, writes `bufCells_[1 - activeIdx_]`, then host flips `activeIdx_ ^= 1` |
| **Pass 3** | `surfaceLiquidDryAgeKernel` | `(16, 16, 1)` (fallback `(8, 8, 1)`) | Identical `[[buffer(0..6)]]` (`cellsIn`, `cellsOut`, `geom`, `forcing`, `species`, `substrates`, `p`) | None (`0`) | Reads `bufCells_[activeIdx_]`, writes `bufCells_[1 - activeIdx_]`, then host flips `activeIdx_ ^= 1` |
| **Pass 4** | `surfaceLiquidResolveOpticsKernel` | `(16, 16, 1)` (fallback `(8, 8, 1)`) | `0`: `cellsIn` (`bufCells_[activeIdx_]`) · `1`: `opticalOut` (`SurfaceLiquidOpticalState*`, `48 B`, write) · `2..6`: `geom`, `forcing`, `species`, `substrates`, `p` (`dtS = 0`) | None (`0`) | Runs once per frame after all `substeps_per_frame` complete; computes central-difference meniscus slopes & spectral optical state |

### 5.5 Built-In Porous Substrate Presets (`PorousSubstrateKind`)

All 9 presets are built via `makeBuiltinPorousSubstrate(uint32_t kind)` (`kSubstrateBuiltinCount = 9`); up to `256` total substrates can be registered via `SurfaceLiquidField::registerSubstrate`.

| ID | Enumerator | $\phi$ | $r_{\text{pore}}$ ($\mu\text{m}$) | $z_{\max}$ (mm) | $k_u / k_v$ ($\text{m}^2$) | $\alpha_{\text{VG}} / n_{\text{VG}}$ | $\theta_0$ ($^\circ$) | Coat Barrier | Acid React | Shrink-Swell | Solid IOR | Base Rough / Fric | Sorption Mult |
|---:|---|---:|---:|---:|---|---|---:|---:|---:|---:|---:|---|---:|
| **0** | `kSubstrateImpermeableGlass` | `0.00` | `1.0` | `0` | `0` / `0` | `1.0` / `2.0` | `32` | `1.00` | `0.02` | `0.00` | `1.52` | `0.06` / `0.55` | `0.00` |
| **1** | `kSubstratePolishedStone` | `0.04` | `2.0` | `5` | `2.0e-13` / `2.0e-13` | `0.6` / `1.8` | `42` | `0.25` | `0.18` | `0.05` | `1.54` | `0.28` / `0.72` | `0.35` |
| **2** | `kSubstrateRoughSandstone` | `0.22` | `12.0` | `25` | `1.8e-11` / `1.8e-11` | `1.8` / `2.1` | `28` | `0.00` | `0.30` | `0.10` | `1.54` | `0.74` / `0.88` | `0.75` |
| **3** | `kSubstrateOakWoodGrain` | `0.42` | `18.0` | `15` | `9.6e-11` / `1.2e-11` ($8\times$ aniso) | `2.2` / `1.9` | `35` | `0.00` | `0.40` | `0.35` | `1.53` | `0.58` / `0.78` | `1.25` |
| **4** | `kSubstrateWovenLinen` | `0.62` | `25.0` | `4` | `2.6e-10` / `1.0e-10` ($2.6\times$ aniso) | `3.0` / `2.2` | `22` | `0.00` | `0.55` | `0.25` | `1.54` | `0.82` / `0.85` | `1.50` |
| **5** | `kSubstrateRawLeather` | `0.28` | `8.0` | `6` | `1.4e-11` / `1.1e-11` | `1.5` / `1.7` | `48` | `0.15` | `0.50` | `0.40` | `1.53` | `0.52` / `0.80` | `1.30` |
| **6** | `kSubstrateLimestoneReactive` | `0.18` | `7.0` | `20` | `8.5e-12` / `8.5e-12` | `1.4` / `1.85` | `34` | `0.00` | `0.95` | `0.10` | `1.58` | `0.42` / `0.82` | `0.80` |
| **7** | `kSubstrateClaySoil` | `0.46` | `4.0` | `40` | `6.0e-12` / `6.0e-12` | `0.9` / `1.45` | `26` | `0.00` | `0.35` | `0.92` | `1.56` | `0.88` / `0.90` | `1.15` |
| **8** | `kSubstratePaintedMetal` | `0.00` | `1.0` | `0` | `0` / `0` | `1.0` / `2.0` | `64` | `0.92` | `0.65` | `0.00` | `1.50` | `0.22` / `0.62` | `0.08` |

---

## 6. Wave B Cross-Pipeline Coupling — Materials, Visuals, Reflections, Caustics, Shadows & LightStudio

Wave B wires `SpectralOptics.h`, `LiquidSpecies.h`, `SurfaceLiquidField`, and `PhysicalFieldBus` into every material and rendering stage without bloating dry/clean base records:

### 6.1 Materials & Thermomechanical Phase Coupling

| Subsystem & Header | Companion / Bridge ABI | Key Functions & Physical Coupling |
|---|---|---|
| **`SubstrateMaterial.h`** (`engine::materials`) | `GpuMaterialRecord` stays strictly `64 B`. Opt-in companion sideband `GpuLiquidStainRecord` (`64 B`, 11 `GpuLiquidStainFlags` bits) + `engine::materials::SurfaceLiquidOpticalState` (`64 B`). | `composeLiquidStainRecord(...)` packs live liquid, Kubelka–Munk stain, oil index-matching textile translucency, and 48-mode decay deltas. `evaluateSubstrateWithLiquidStainBrdf(baseMat, sideband, v, l)` evaluates Kulla–Conty GGX + reciprocal diffuse + Charlie sheen + Kubelka–Munk + Lekner–Dorf + Snell 2-way Beer–Lambert + Airy/dielectric coat while strictly guaranteeing **White-Furnace energy conservation** $E(\mu) \le 1.000$ (verified via `integrateWhiteFurnaceWithLiquidStain`). `evaluateSubstrateWithLiquidStainTransmittance` guarantees $E_{\text{reflect}}(\mu) + T_{\text{transmit}}(\mu) \le 1.000$ per channel for oiled textiles/paper (oil $n\approx 1.485$ matching linen $n\approx 1.54$ cuts fiber Fresnel scatter by $> 99\%$). |
| **`StratifiedInterior.h`** (`engine::materials::frontier`) | `StratifiedMaterialProfile` (`128 B`, 4 strata × `28 B`), `StratifiedSeepageDecayQuery` (`64 B`), `StratifiedSeepageDecayEval` (`64 B`), `StratifiedSeepageBatchParams` (`32 B`). | `computeSpeciesAnisotropicSorptivityMmRootS` scales water sorptivity $S$ by $\sqrt{\frac{\sigma\cos\theta\,\mu_{\text{ref}}\,p_{\text{aniso}}}{\sigma_{\text{ref}}\cos 38^\circ\,\mu_{\text{eff}}}}$. `computeDryingFrontRetreatMm` tracks Stage-II diffusive retreat $z_{\text{dry}} = S_{\text{dry}}\sqrt{t_{\text{dry}}}$. `evaluateStratifiedSeepageWithDecay` composes layered Boltzmann `erfc` moisture fronts, retarded pigment front $z_{\text{stain}} = R_f z_{\text{wet}}$, salt efflorescence stratum deposition near $z_{\text{dry}}$, decay stratum exposure, and unified `evalPorousStainAlbedo`. |
| **`ThermomechanicalPhase.h`** (`engine::materials::frontier`) | `ThermoPhaseState` (`16 B`) paired with companion `ThermoChemicalPhaseState` (`32 B`), `ThermoSpeciesEnvForcing` (`64 B`), `ThermoSpeciesCoupledOutput` (`96 B`), `ThermoSpeciesBatchParams` (`32 B`). | `evaluateBelcourThinFilmRgb` delegates 100% to `SpectralOptics::evalAiryThinFilmRgb` (steel oxide temper & oil slicks). `computePenmanEvaporationRateKgM2S` implements Penman (1948) combination radiative + aerodynamic sub-boiling evaporation ($\gamma = 66.5\text{ Pa/K}$, Buck saturation vapor pressure). `stepThermoSpeciesPhaseElement` couples evaporative cooling ($-\Delta m L_v / C_A$), boiling loss, freezing plateau ($273.15\text{ K}$, $L_f = 334\text{ kJ/kg}$), Wagner–Arrhenius oxide growth, martensitic quench hardening, coagulation, salt efflorescence, and acid etching. |
| **`WeatheringField.h`** (`engine::materials`) | `LocationContext` (`64 B`), `WeatheringEnvironment` (`96 B`), `WeatheringLiveLiquidDecayInput` (`160 B`), `WeatheringResolvedMaterialPair` (`128 B` = `64 B` material + `64 B` sideband), `WeatheringLiquidDecayUniforms` (`208 B`). | `evolveWeatheringWithLiquidAndDecay(...)` fuses continuous spatial weathering (runoff streaks, moss, UV bleach, salinity oxidation, traffic wear, char, scratches) with live `SurfaceLiquidOpticalState` and `DecayDeformationEval` (`96 B`), adjusting friction, fracture toughness ($G_c / \sqrt{K_t}$), porosity, sheen, anisotropy, and emitting the paired `GpuMaterialRecord` + `GpuLiquidStainRecord`. |

### 6.2 Visuals, Reflections, Caustics, Shadows & Spectral Lighting Coupling

| Subsystem & Header | New Flags / ABI | Key Functions & Optical Behavior |
|---|---|---|
| **`AaaShadingModels.h`** (`engine::render::visuals`) | `kAaaLobeLiquidFilm = 1<<8`, `kAaaLobeDecayCoupling = 1<<9`; `AaaSurfaceLiquidDecayState` (`96 B`). | `makeAaaLiquidDecayStateFromEval(ev, speciesId, ...)` packages species film depth, pore saturation, stain load, meniscus edge, decay tint/rough/metal/AO/perforation/thin-film/glint/emissive for GPU BRDF evaluation (`AaaShadingUniforms` `224 B`). |
| **`HybridReflections.h`** (`engine::render::visuals`) | `kHybridReflFlagSpeciesOptics = 1<<5`; `LiquidFilmOpticsResult`. | `evaluateLiquidSpeciesFilmOptics(cosThetaI, baseRoughness, wetness, filmDepthCm, sp, ageSec, tempC, rh01)` evaluates per-species Airy thin-film oil sheen or exact dielectric Fresnel, Snell two-way Beer–Lambert transmittance (strictly enforcing `fresnelRgb + totalTransmitRgb <= 1.0`), species roughness collapse, Navier–Stokes viscous capillary ripple damping (`hybridReflCapillaryDamping`), and Young contact-angle meniscus tilt (`hybridReflMeniscusTiltGain`). |
| **`SpectralCaustics.h`** (`engine::render::lighting`) | `kOpticalMediumLiquidSpecies = 4u`, `kCausticFlagLiquidSpecies = 1<<3`, `kCausticFlagUniformSingleSlab = 1<<4`; `CausticUniforms` (`112 B`), `ThinFilmQuery` (`32 B`), `ThinFilmResult` (`16 B`). | Extends published Sellmeier media (Water, N-BK7 Crown, SF2 Flint, Type IIa Diamond) with arbitrary `LiquidSpeciesGpu` via `specLiquidSpeciesIor` (`evalCauchyIor` using aged IOR & Abbe number $V_d$) and wavelength-resolved Beer–Lambert + turbidity caustic attenuation (`specLiquidSpeciesTransmittanceWavelength`). Delegates all thin-film Airy/Belcour queries directly to `SpectralOptics.h`. |
| **`SoftCachedShadows.h`** (`engine::render::lighting`) | `kShadowCasterLiquidSurface = 4u`, `kShadowCasterDecayPerforated = 5u`, `kShadowCasterFlagUseDecayAtlas = 1<<1`; `ShadowCasterGpu` (`64 B`). | `shadowEvalLiquidSurfaceTransmittance(sigmaRgbM, turbidityScatterM, thicknessM, liquidIor)` multiplies dielectric entry transmission $(1 - F_0)$ by Beer–Lambert spectral absorption + turbidity extinction (`evalBeerLambertTransmittance`), casting crimson blood shadows or amber oil shadows. `shadowEvalDecayPerforationMask` generates deterministic PCG Voronoi/fBm light-leak perforations for moth-eaten cloth / rotted slats alongside 4-harmonic Fejér-monotonic FOM (`shadowEvaluateFejerFomTransmittance`). |
| **`LightStudio.hpp`** (`engine::render::lighting`) | `StudioLightRecord` (`64 B`), companion `StudioLightSpectralMeta` (`16 B`), `7` calibrated 81-bin `[380, 780] nm` (`5 nm` step) illuminant SPDs + CAT16 chromatic adaptation. | `StainAbsorption::standard()` encodes Prahl (1999) / Zijlstra (2000) hemoglobin absorption bands including the **Soret-to-Q blue absorption wing (`455–458 nm`)** (`HbO2` `414/458/500/542/576 nm`, `MetHb` `406/455/505/578/630 nm`, `Hemichrome` `412/458/536/570/640 nm`), overridable via optional 81-bin JSON arrays in `LightStudioConfig`. `evaluateIlluminantStainResponse` and `evaluateIlluminantSpeciesResponse` compute exact metamerism ($\Delta E_{76}$, $\Delta E_{2000}$, chromaticity shift) of fresh/aged blood (reciprocal Kubelka–Munk $K/S = k_{\text{tot}}/0.16$), copper verdigris, Airy oil iridescence, and red wine under D65 vs High-Pressure Sodium vs Candle vs Bioluminescent SPDs. `publishToPhysicalFieldBus(bus, refWorldPosCm)` pushes up to 32 active studio lights (auto-tagging the brightest as `kIlluminantFlagDominant`) into `PhysicalFieldBus::SpectralIlluminantPort` with **0 heap allocations**. |

#### Prahl (1999) / Zijlstra (2000) Hemoglobin Soret Blue-Wing (`455–458 nm`) Calibration (`LightStudio.hpp`)

In `LightStudio.hpp` (`StainAbsorption::standard()`), each of the three Bremmer hemoglobin populations is sampled on an 81-bin `[380, 780] nm` (`5 nm` step) grid with Gaussian bands $G(\lambda;\mu,\sigma) = \exp\!\left(-\frac{1}{2}\left(\frac{\lambda-\mu}{\sigma}\right)^2\right)$ that explicitly include the strong **Prahl (1999) / Zijlstra (2000) Soret-to-Q blue absorption wing (`455–458 nm`)**:

- **Oxyhemoglobin ($\text{HbO}_2$):** $0.018 + 2.40\,G(414, 22) + \mathbf{1.35\,G(458, 36)} + 0.85\,G(542, 16) + 0.95\,G(576, 13) + 0.35\,G(500, 32)$
- **Methemoglobin ($\text{met-Hb}$):** $0.065 + 2.20\,G(406, 24) + \mathbf{1.25\,G(455, 38)} + 0.68\,G(505, 32) + 0.52\,G(578, 24) + 0.42\,G(630, 22)$
- **Hemichrome ($\text{HC}$):** $0.140 + 1.95\,G(412, 26) + \mathbf{1.15\,G(458, 40)} + 0.72\,G(536, 28) + 0.62\,G(570, 30) + 0.48\,G(640, 45)$

Without this `455–458 nm` blue wing, synthetic narrow-band Gaussians leak spurious blue reflectance between the `414 nm` Soret peak and `542 nm` Q-band; with it, reciprocal infinite-layer Kubelka–Munk ($K/S = k_{\text{tot}} / 0.16$, $R = 1/(1 + K/S + \sqrt{(K/S)(K/S + 2)})$) reproduces true arterial crimson under D65 and accurate brown-black metamerism under narrow-band `589 nm` High-Pressure Sodium (`dE76 = 20.0`). Each stock can override any individual population independently via `oxygenated_absorption_380_780_5nm`, `methemoglobin_absorption_380_780_5nm`, or `hemichrome_absorption_380_780_5nm` in `LightStudioConfig`.

---

## 7. Complete Mirrored JSON Configuration Reference

All three Wave A JSON configs enforce `schema_version == 1` and strict unknown-key rejection via `engine::core::ConfigReader::finishStrict()`.

### 7.1 `OrraMetal/Engine/Config/Physics/Thermo/liquid_species_config.json`

Loaded via `LiquidSpeciesConfig::loadDefaultConfig(registry)` (`"Physics/Thermo/LiquidSpecies"`):

| JSON Key | C++ Field | Default | Allowed Range | Purpose |
|---|---|---:|---|---|
| `schema_version` | *(required)* | `1` | `1` | Strict config schema version |
| `default_ambient_temp_c` | `defaultAmbientTempC` | `20.0` | `[-50.0, 120.0]` | Fallback ambient temperature ($^\circ\text{C}$) |
| `default_relative_humidity` | `defaultRelativeHumidity` | `0.55` | `[0.0, 1.0]` | Fallback ambient relative humidity |
| `default_substrate_solid_ior` | `defaultSubstrateSolidIor` | `1.52` | `[1.05, 3.0]` | Default mineral/fiber grain IOR for Lekner–Dorf index matching |
| `max_custom_species_hint` | `maxCustomSpeciesHint` | `0` | `>= 0` | Pre-reservation hint (`0` = unbounded dynamic growth) |
| `enable_hemoglobin_biphasic_kinetics` | `enableHemoglobinBiphasicKinetics` | `true` | `bool` | Enable Bremmer biphasic blood aging |
| `enable_carreau_yasuda_rheology` | `enableCarreauYasudaRheology` | `true` | `bool` | Enable non-Newtonian shear-thinning viscosity |
| `enable_spectral_airy_thin_film` | `enableSpectralAiryThinFilm` | `true` | `bool` | Enable 16-pt CIE Airy thin-film reflectance |
| `enable_coffee_ring_outflow` | `enableCoffeeRingOutflow` | `true` | `bool` | Enable Deegan rim-concentrating solute transport |
| `enable_lekner_dorf_index_matching` | `enableLeknerDorfIndexMatching` | `true` | `bool` | Enable Twomey/Lekner–Dorf pore index-matching darkening |
| `custom_species` | `customSpecies` | `[]` | `array<object>` (`0..∞`) | Unbounded custom species definitions (validated against built-in collisions & physical invariants: `zero_shear >= base`, `rec <= adv`, `freezing < boiling`, `validateLiquidSpeciesGpu`) |

Each entry in `custom_species[]` requires: `name`, `flags` (0..32 tokens from §3.1), `density_kg_m3` `[10, 25000]`, `base_viscosity_pa_s` `[1e-6, 1e6]`, `zero_shear_viscosity_pa_s` `[1e-6, 1e7]`, `yield_stress_pa` `[0, 1e6]`, `power_law_index_n` `[0.05, 3.0]`, `relaxation_time_sec` `[0, 1e4]`, `surface_tension_n_m` `[1e-4, 2.0]`, `d_sigma_dt_n_m_k` `[-0.05, 0.05]`, `contact_angle_adv_deg` `[0, 180]`, `contact_angle_rec_deg` `[0, 180]`, `vapor_pressure_20c_pa` `[0, 1e7]`, `volatility_scale` `[0, 100]`, `boiling_temp_k` `[50, 5000]`, `freezing_temp_k` `[10, 4000]`, `ior_589` `[1.0, 4.0]`, `abbe_number` `[0, 200]`, `turbidity_scatter_m` `[0, 1e6]`, `thin_film_max_nm` `[0, 5000]`, `absorption_fresh_rgb` (`vec3` `[0, 1e6]`), `chromophore_load` `[0, 1]`, `absorption_aged_rgb` (`vec3` `[0, 1e6]`), `aged_ior` `[1.0, 4.0]`, `stain_k_rgb` (`vec3` `[0, 1e4]`), `sorption_affinity` `[0, 1]`, `stain_s_rgb` (`vec3` `[0, 1e4]`), `water_washout_solubility` `[0, 1]`, `dried_crust_rgb` (`vec3` `[0, 1]`), `dried_crust_roughness` `[0.01, 1.0]`, `chroma_retardation_rf` `[0.01, 1.0]`, `coagulation_rate_per_s` `[0, 10]`, `oxidation_rate_per_hr` `[0, 1000]`, `viscosity_activation_k` `[0, 50000]`, `efflorescence_solute_frac` `[0, 1]`, `desiccation_shrinkage` `[0, 1]`, `corrosive_etch_rate_per_hr` `[0, 100]`, and `coffee_ring_affinity` `[0, 1]`.

### 7.2 `OrraMetal/Engine/Config/Core/physical_field_bus_config.json`

Loaded via `PhysicalFieldBusConfig::loadDefaultConfig(registry)` (`"Core/PhysicalFieldBus"`):

| JSON Key | C++ Field | Default | Allowed Range | Purpose |
|---|---|---:|---|---|
| `schema_version` | *(required)* | `1` | `1` | Strict schema version |
| `max_surface_deposit_events_per_frame` | `maxSurfaceDepositEventsPerFrame` | `16384` | `[0, 1048576]` | Port 2 MPSC ring capacity (`0` = dynamic unbounded if `!strictZeroAlloc`) |
| `max_pressure_impulse_events_per_frame` | `maxPressureImpulseEventsPerFrame` | `4096` | `[0, 1048576]` | Port 1 MPSC ring capacity (`0` = dynamic unbounded if `!strictZeroAlloc`) |
| `enable_velocity_pressure_port` | `enableVelocityPressurePort` | `true` | `bool` | Enable Port 1 |
| `enable_surface_liquid_port` | `enableSurfaceLiquidPort` | `true` | `bool` | Enable Port 2 |
| `enable_thermal_phase_port` | `enableThermalPhasePort` | `true` | `bool` | Enable Port 3 |
| `enable_porous_substrate_port` | `enablePorousSubstratePort` | `true` | `bool` | Enable Port 4 |
| `enable_geometry_sdf_port` | `enableGeometrySdfPort` | `true` | `bool` | Enable Port 5 |
| `enable_spectral_illuminant_port` | `enableSpectralIlluminantPort` | `true` | `bool` | Enable Port 6 |
| `enable_audio_acoustics_synergy` | `enableAudioAcousticsSynergy` | `true` | `bool` | Gate `sampleAcousticWetFoley` |
| `enable_ai_senses_synergy` | `enableAiSensesSynergy` | `true` | `bool` | Gate `sampleSensoryTrail` |
| `strict_zero_alloc_steady_state` | `strictZeroAllocSteadyState` | `true` | `bool` | Forbid dynamic overflow heap allocs in steady state |

### 7.3 `OrraMetal/Engine/Config/Physics/Fluids/Frontier/surface_liquid_field_config.json`

Loaded via `SurfaceLiquidFieldConfig::loadDefaultConfig(registry)` (`"Physics/Fluids/Frontier/SurfaceLiquidField"`):

| JSON Key | C++ Field | Default | Allowed Range | Purpose |
|---|---|---:|---|---|
| `schema_version` | *(required)* | `1` | `1` | Strict schema version |
| `enabled` | `enabled` | `true` | `bool` | Master switch (`false` = `0 B` allocated) |
| `grid_dim_x` | `gridDimX` | `256` | `[4, 2048]` | Patch X resolution (`grid_dim_x * grid_dim_y <= 16,777,216`) |
| `grid_dim_y` | `gridDimY` | `256` | `[4, 2048]` | Patch Y resolution |
| `cell_size_m` | `cellSizeM` | `0.01` | `[0.0005, 1.0]` | Cell spacing $\Delta x$ (m) |
| `substeps_per_frame` | `substepsPerFrame` | `2` | `[1, 32]` | Substeps per `stepCpu`/`stepFrameGpu` |
| `max_substep_dt_s` | `maxSubstepDtS` | `0.05` | `[1e-4, 0.5]` | Substep $\Delta t$ clamp (s) |
| `gravity_mps2` | `gravityMps2` | `9.80665` | `[0.0, 50.0]` | Reference gravitational magnitude ($\text{m/s}^2$) |
| `max_rivulet_speed_mps` | `maxRivuletSpeedMps` | `6.0` | `[0.05, 50.0]` | Face rivulet speed clamp (m/s) |
| `contact_pinning_scale` | `contactPinningScale` | `1.0` | `[0.0, 20.0]` | Furmidge hysteresis pinning gain |
| `capillary_spread_scale` | `capillarySpreadScale` | `1.0` | `[0.0, 20.0]` | Free-surface capillary smoothing gain |
| `wind_shear_drag_coeff` | `windShearDragCoeff` | `0.035` | `[0.0, 1.0]` | Aerodynamic wind shear drag $C_d$ |
| `evaporation_rate_scale` | `evaporationRateScale` | `0.00015` | `[0.0, 1.0]` | Global evaporation velocity prefactor (m/s) |
| `subsurface_evap_ratio` | `subsurfaceEvapRatio` | `0.35` | `[0.0, 1.0]` | Pore evaporation ratio once $h_{\text{film}} < 20\ \mu\text{m}$ |
| `boiling_evap_boost` | `boilingEvapBoost` | `18.0` | `[0.0, 200.0]` | Superheat boiling acceleration |
| `coffee_ring_outflow_gain` | `coffeeRingOutflowGain` | `1.8` | `[0.0, 20.0]` | Deegan radial capillary replenishment gain |
| `coffee_ring_edge_evap_boost` | `coffeeRingEdgeEvapBoost` | `1.8` | `[0.0, 10.0]` | Pinned contact-line evaporation multiplier |
| `solute_to_stain_optical_scale` | `soluteToStainOpticalScale` | `1000.0` | `[1.0, 1e6]` | Converts precipitated solute column (m) to KM stain optical load |
| `sorption_binding_rate_per_s` | `sorptionBindingRatePerS` | `0.015` | `[0.0, 10.0]` | Chromophore-to-fiber irreversible sorption rate ($\text{s}^{-1}$) |
| `max_acid_etch_depth_mm` | `maxAcidEtchDepthMm` | `5.0` | `[0.05, 50.0]` | Physical depth corresponding to `acidEtch01 == 1.0` |
| `default_ambient_temp_c` | `defaultAmbientTempC` | `20.0` | `[-50.0, 120.0]` | Default cell forcing temperature ($^\circ\text{C}$) |
| `default_relative_humidity` | `defaultRelativeHumidity` | `0.5` | `[0.0, 1.0]` | Default cell forcing relative humidity |
| `resolve_view_cos_theta` | `resolveViewCosTheta` | `0.85` | `[0.05, 1.0]` | Reference $\cos\theta_v$ for Pass 4 Beer–Lambert & Airy resolve |
| `enable_rivulet_transport` | `enableRivuletTransport` | `true` | `bool` | Toggle Pass 1 (`kSlfFeatureRivuletTransport`) |
| `enable_porous_seepage` | `enablePorousSeepage` | `true` | `bool` | Toggle Pass 2 (`kSlfFeaturePorousSeepage`) |
| `enable_evaporation_and_aging` | `enableEvaporationAndAging` | `true` | `bool` | Toggle Pass 3 drying/aging (`kSlfFeatureEvapAndAging`) |
| `enable_coffee_ring` | `enableCoffeeRing` | `true` | `bool` | Toggle Deegan coffee-ring outflow (`kSlfFeatureCoffeeRing`) |
| `enable_airy_iridescence` | `enableAiryIridescence` | `true` | `bool` | Toggle Airy thin-film interference (`kSlfFeatureAiryIridescence`) |
| `enable_acid_etching` | `enableAcidEtching` | `true` | `bool` | Toggle irreversible acid etching (`kSlfFeatureAcidEtching`) |

---

## 8. Copy-Paste C++20 & Metal Integration Examples

### 8.1 End-to-End Surface Liquid, PhysicalFieldBus, Species Catalog & White-Furnace Optical Resolve (C++20)

```cpp
#include "Engine/Color/SpectralOptics.h"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Materials/SubstrateMaterial.h"
#include "Engine/Physics/Fluids/Frontier/SurfaceLiquidField.hpp"
#include "Engine/Physics/Thermo/LiquidSpecies.hpp"

#include <cassert>
#include <cstdio>

void runSurfaceLiquidAndOpticsExample( engine::core::ConfigRegistry& registry ) {
    namespace thermo = engine::physics::thermo;
    namespace fields = engine::core::fields;
    namespace fluids = engine::physics::fluids::frontier;
    namespace mat    = engine::materials;

    // 1. Load strict mirrored JSON configs
    const auto* spCfg  = thermo::LiquidSpeciesConfig::loadDefaultConfig( registry ).value();
    const auto* busCfg = fields::PhysicalFieldBusConfig::loadDefaultConfig( registry ).value();
    const auto* slfCfg = fluids::SurfaceLiquidFieldConfig::loadDefaultConfig( registry ).value();

    // 2. Initialize catalog + optional custom species (zero hardcoded cap)
    thermo::LiquidSpeciesCatalog catalog;
    catalog.initializeFromConfig( *spCfg );

    thermo::LiquidSpeciesGpu alchemicalIchor =
        thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesPineResinSap );
    alchemicalIchor.ior589 = 1.56f;
    alchemicalIchor.thinFilmMaxNm = 520.0f;
    alchemicalIchor.flags |= thermo::kLiquidFlagThinFilmIridescent;
    const uint32_t ichorId = catalog.registerSpecies( "alchemical_ichor", alchemicalIchor );

    // 3. Initialize 6-port PhysicalFieldBus & 3D SurfaceLiquidField patch (e.g. oak plank floor)
    fields::PhysicalFieldBus bus( *busCfg );
    fluids::SurfaceLiquidField field;
    fluids::SurfaceLiquidFieldConfig patchCfg = *slfCfg;
    patchCfg.gridDimX = 64u;
    patchCfg.gridDimY = 64u;
    field.initialize( patchCfg, &catalog );
    field.configurePlanarSurface( simd_make_float3( 0.0f, 0.0f, 0.0f ),
                                  simd_make_float3( 1.0f, 0.0f, 0.0f ),
                                  simd_make_float3( 0.0f, 1.0f, 0.0f ),
                                  fluids::kSubstrateOakWoodGrain,
                                  fluids::SlfF3{ 0.42f, 0.28f, 0.16f },
                                  /*grainAngleRad=*/0.0f );
    const bool attached = field.attachToBus( bus );
    assert( attached );

    // 4. Emit a 2.5 mL arterial blood deposit via Port 2 wait-free ring
    bus.beginFrame();
    fields::SurfaceDepositEventGpu ev{};
    ev.worldX = 0.32f;
    ev.worldY = 0.32f;
    ev.worldZ = 0.0f;
    ev.volumeMl = 2.5f;
    ev.speciesAndFlags = fields::packSurfaceDepositMeta(
        fields::kLiquidSpeciesArterialBlood, fields::kDepositSourceWound, fields::kDepositFlagNone );
    ev.impactSpeedMps = 3.5f;
    ev.tempC = 37.0f;
    (void)bus.surfaceLiquid().pushSurfaceDeposit( ev );

    // 5. Ingest deposits, step 4-pass physics & sample emergent synergies
    const uint32_t ingested = field.ingestBusDeposits( bus );
    assert( ingested == 1u );
    field.stepCpu( 1.0f / 60.0f );

    const simd_float3 queryPos = simd_make_float3( 0.32f, 0.32f, 0.0f );
    const float footingFric = bus.sampleEffectiveFootingFriction( 0.80f, queryPos );
    const fields::AcousticWetFoleyBlend foley = bus.sampleAcousticWetFoley( queryPos );
    const fields::SensoryTrailEmission trail = bus.sampleSensoryTrail( queryPos );
    const fields::SurfaceLiquidSample busSample = bus.surfaceLiquid().sampleSurfaceLiquid( queryPos );

    // 6. Bridge into Wave B SubstrateMaterial 64 B companion sideband & White-Furnace BRDF
    const mat::SubstrateStack baseStack = mat::makePresetStack( mat::kSubstrateWeatheredOak );
    const mat::SubstratePhysicsParams phys = mat::defaultSubstratePhysicsParams();
    const mat::EvaluatedSubstrate evalSub = mat::evaluateSubstrateStack( baseStack, phys );

    const mat::SurfaceLiquidOpticalState matLiq = mat::makeSurfaceLiquidOpticalStateFromBusSample(
        busSample, /*tempC=*/20.0f, /*rh=*/0.55f, /*stainConc=*/0.8f );
    const engine::physics::deformation::multiscale::DecayDeformationEval noDecay{};
    const mat::GpuLiquidStainRecord sideband = mat::composeLiquidStainRecord(
        evalSub, matLiq, catalog.byId( thermo::kLiquidSpeciesArterialBlood ), noDecay,
        /*hasLiquid=*/true, /*hasDecay=*/false );

    const mat::SubF3 v = mat::SubF3{ 0.0f, 0.0f, 1.0f };
    const mat::SubF3 l = mat::SubF3{ 0.5f, 0.0f, 0.8660254f };
    const mat::SubF3 brdf = mat::evaluateSubstrateWithLiquidStainBrdf( evalSub, sideband, v, l );

    std::printf( "ichorId=%u fric=%.3f splashW=%.2f smellClass=%u brdf=(%.4f,%.4f,%.4f)\n",
                 ichorId, footingFric, foley.splashWeight, trail.smellChemicalClass,
                 brdf.x, brdf.y, brdf.z );
}
```

### 8.2 Metal 3.1 GPU Compute Runner Dispatch (`SurfaceLiquidFieldGpuRunner`, Objective-C++)

```objc
#import <Metal/Metal.h>
#include "Engine/Physics/Fluids/Frontier/SurfaceLiquidField.hpp"

double stepSurfaceLiquidOnMetal( id<MTLDevice> device, id<MTLCommandQueue> queue,
                                 const std::filesystem::path& orraRoot,
                                 engine::physics::fluids::frontier::SurfaceLiquidField& cpuField ) {
    using namespace engine::physics::fluids::frontier;

    // 1. Compile unified SpectralOptics + LiquidSpecies + SurfaceLiquidField Metal source
    const std::string src = loadMergedSurfaceLiquidMetalSource( orraRoot );
    NSError* err = nil;
    id<MTLLibrary> lib = [device newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
                                              options:nil
                                                error:&err];
    if ( lib == nil ) {
        throw std::runtime_error( err ? err.localizedDescription.UTF8String : "Metal compile error" );
    }

    // 2. Allocate double-buffered shared GPU buffers (9.0 MiB at 256x256) and upload initial state
    SurfaceLiquidFieldGpuRunner runner;
    runner.init( device, queue, lib, cpuField.config() );
    runner.uploadFromField( cpuField );

    // 3. Dispatch 4-pass compute pipeline (0 steady-state heap allocations)
    const double gpuMs = runner.stepFrameGpu( 1.0f / 60.0f );
    runner.downloadToField( cpuField );
    return gpuMs;
}
```

---

## 9. Live Apple M5 Max Verification Scorecard

All figures below are captured verbatim from live Apple M5 Max Metal 3.1 GPU + 18-core ARM64 CPU verification runs (`-std=c++20 -O3 -Wall -Wextra -Werror`, Metal 3.1 `-Wall -Werror`, `0 NaN/Inf`).

### 9.1 Wave A — `SpectralOptics` & `LiquidSpecies` (`LiquidSpeciesAndOpticsTest.mm`)

| Gate / Suite | Live Apple M5 Max Measured Result | Status |
|---|---|---|
| **Static & Boundary Gates** | `clang-format` clean; Config Mirror Check `checked = 272` (`Engine = 233`, `Game = 39`, `violations = 0`); Boundary Check `scanned = 1978` (`Engine = 435`, `0` leaks/violations); Pure C++20 & Metal 3.1 (`-Wall -Werror`) standalone compiles clean | **PASS** |
| **Suite 0 (ABI & Catalog)** | `LiquidSpeciesGpu = 192 B` (`align 16 B`), `14` builtins = `2688 B` (`< 3 KiB`), strict mirrored JSON + `5` negative controls + `81` unbounded custom species + `0` steady allocs | **PASS** |
| **Suite 1 (Energy & Oracles)** | `3960` energy-conservation sweeps in `[0, 1]`; Fresnel / Sellmeier / Cauchy / Airy / Kubelka–Munk analytical oracles & White-Furnace verified | **PASS** |
| **Suite 2 (Wetting & Rheology)** | Lekner–Dorf oil > water darkening (`0.255 < 0.316 < 0.550`, `R/B 2.67 > 2.52 > 1.96`); Blood `shear = 14.3×` / `clot = 141×` / Bremmer `T + RH`; Oil iridescence; Ink / Brine / Mud / Resin / Acid verified | **PASS** |
| **Suite 3 (Metal 3.1 Parity)** | Metal 3.1 strict `-Werror` compile + `256` queries × `32` channels CPU == GPU parity (`max err = 7.61e-05 < 1e-4`) | **PASS** |

### 9.2 Wave A — `PhysicalFieldBus` (`PhysicalFieldBusTest.mm`)

| Gate / Suite | Live Apple M5 Max Measured Result | Status |
|---|---|---|
| **Static, ODR & GPU Round-Trip** | Mirror/Boundary checks `0` violations; Metal 3.1 (`-Wall -Werror`) ABI compile + live GPU round-trip + GPU view handles; Pure C++20 $\leftrightarrow$ ObjC++ ODR layout parity verified (`5888 B`) | **PASS** |
| **Config & Zero-Cost Lifecycle** | Mirrored config schema + upward overrides + dynamic unbounded + negative controls; zero-cost unattached & disabled paths + 16-slot producer lifecycle (`0` allocs) | **PASS** |
| **18-Core Lock-Free MPSC Stress** | Concurrent mid-frame drain + overflow: `deposits = 73728`, `pressures = 18432`, `steadyAllocs = 0` | **PASS** |
| **Emergent Synergies** | Blood (`mu 0.178713 -> 1.11634`, `smell 0.918825 -> 0.00126336`), `wetSandPeak = 873.6 Pa`, `puddleSplash = 0.846154`, `brineCrunch = 1`, `queryAllocs = 0` | **PASS** |

### 9.3 Wave A — `SurfaceLiquidField` (`SurfaceLiquidFieldTest.mm`)

| Suite | Live Apple M5 Max Measured Result | Status |
|---|---|---|
| **Suite 0 (ABI & VRAM)** | `32 B` ABI, strict JSON config + `5` negative overrides, `0 B` opt-in, `256×256` VRAM = **`9.01 MiB`** (**`14.2×` leaner than UE 5.9 `128 MiB`**) | **PASS** |
| **Suite 1 (Transport & Rheology)** | Mass conservation (`< 1e-5`), vertical wall pinning vs breakaway, blood clotting & mud slump rheology, Rayson/Lucas age advection verified | **PASS** |
| **Suite 2 (Wicking & Chromatography)** | Anisotropic wood Washburn wicking (`varU/varV = 3.37×`, `rot = 3.37×`) & chromatography halo (`r2_solv/r2_pig = 1.79×`, `c_halo/c_core = 0.17`) | **PASS** |
| **Suite 3 (Drying & Aging)** | Deegan coffee-ring, Bremmer arterial blood red $\to$ brown aging, oil Airy iridescence & persistence, salt efflorescence, mud cracks & acid pit-etch verified | **PASS** |
| **Suite 4 (`PhysicalFieldBus`)** | Wind shear, boiling thermal acceleration, deposit ingestion, footing/sensory synergy & substrate feedback verified | **PASS** |
| **Suite 5 (`SurfaceLiquidField.metal` GPU Parity)** | Metal 3.1 strict `-Werror` compile + 25-step multi-physics CPU == GPU parity (**`maxCellErr = 6.63e-07`**, **`maxOptErr = 1.19e-07 < 1e-3`**), `0 NaN/Inf`, `0` steady-state CPU allocs & `0` GPU VRAM growth (`868352 -> 868352 B`) | **PASS** |

### 9.4 Wave B Lane 4 — Materials, Seepage & Decay (`MaterialsSeepageAndDecayTest.mm`)

| Suite | Live Apple M5 Max Measured Result | Status |
|---|---|---|
| **Suite 0 (ABI & Shaders)** | `GpuMaterialRecord = 64 B`, `GpuLiquidStainRecord = 64 B`, zero-cost sideband, `0` duplicate Airy, mirrored config + `4` negative controls, `5` Metal 3.1 shaders (`-Werror`) | **PASS** |
| **Suite 1 (`SpectralEngine`)** | Airy delegation `delta = 0.00e+00`, GPU optics parity = `3.94e-05`, oil shift `G(0.044) -> B(0.109)` | **PASS** |
| **Suite 2 (`LiquidSpecies` Bridge)** | `6` profiles + `14` builtins valid; blood `mu(0.1/s) = 0.0519 > mu(200/s) = 0.0041`, `clotted = 0.182 Pa*s` | **PASS** |
| **Suite 3 (White-Furnace)** | `75` cases × `5` angles (CPU + GPU): `maxE = 0.99496 <= 1.005`, `max(R+T) = 0.99496`, `minRad = 0.00000`, `parity = 1.18e-04`, `gpu = 22972.9 us` | **PASS** |
| **Suite 4 (Optics Proofs)** | Stone `wet/dry = 0.53`; Linen `T_oil = 0.267 > T_water = 0.203`; Blood `0.2mm/2mm = 3.27`; Blood `0h -> 24h` R: `0.152 -> 0.045`; Ink `0h -> 12h` B: `0.114 -> 0.030` | **PASS** |
| **Suite 5 (`StratifiedInterior`)** | `H2O = 51.7 mm > EtOH = 30.6 mm > Oil = 1.39 mm`; Timber `aniso = 50.3 / 6.5 mm`; Brine `efflor = 0.91`; Decay stratum `0 -> 2`; GPU `parity = 3.81e-06` | **PASS** |
| **Suite 6 (`ThermomechanicalPhase`)** | Penman `EtOH = 1.31e-04 > H2O = 6.67e-05 > Oil = 1.83e-10 kg/m2s`; `gel = 0.85`; `efflor = 1.00`; `acidEtch = 0.78`; GPU `parity = 4.02e-07` | **PASS** |
| **Suite 7 (`WeatheringField`)** | `512` surfaces (buffers `5..6`): `active = 384/512`, `stained = 128`, `emissive = 128`, `perf = 128`, `fric 0.73 -> 0.14`, **`maxDiff = 0 LSB`**, `gpu = 102.5 us` | **PASS** |

### 9.5 Wave B Lane 5 — Visuals, Reflections, Caustics, Shadows & Lighting (`VisualsLiquidOpticsLightingTest.mm`)

| Suite | Live Apple M5 Max Measured Result | Status |
|---|---|---|
| **Suite 0 (ABIs & Configs)** | Exact ABI `static_assert`s (`StudioLightRecord = 64 B`) & `6` mirrored configs | **PASS** |
| **Suite 1 (`AaaShadingModels`)** | White-Furnace `maxE = 0.9995 (<= 1.005)`, blood/oil/meniscus/AO/perforation/emissive & `unifiedShade tex(7..8)` verified | **PASS** |
| **Suite 2 (`HybridReflections`)** | Water (`n = 1.333`) vs Oil (`n = 1.485`, Airy `chroma = 0.0443`, `damp = 0.019`) vs Blood (`n = 1.390`, `R/G = 6543.0×`), `furnaceMax = 0.9414` | **PASS** |
| **Suite 3 (`SpectralCaustics`)** | `Airy == SpectralOptics`; Water (`Y = 16038.4`, `rB = 46.97 < rR = 47.00`), Wine (`R/G = 72.4×` crimson), Oil (`Y = 97.04`), Mud (`Y = 0.0000`) | **PASS** |
| **Suite 4 (`SoftCachedShadows`)** | Liquid Beer–Lambert (Wine/Blood/Water/Oil) & Decay Perforation Light-Leak (`proc hole = 1.00` vs `solid = 0.00`, `atlas hole = 1.00` vs `solid = 0.00`) | **PASS** |
| **Suite 5 (`LightStudio`)** | `64 B` ABI + `7` SPDs; Metamerism `dE76(Na)`: `blood = 20.0`, `verdigris = 57.6`, `oilAiry = 17.7`; `FieldBus SpectralIlluminantPort = 7` lights | **PASS** |
| **Suite 6 (Global Safety)** | Global `0 NaN/Inf` verified across all GPU & CPU readbacks | **PASS** |

---

## 10. Related Engine Manuals

- [Fluids, Thermodynamics, Sparse VDB Combustion, APIC/FLIP & FFT Ocean](FluidsThermoAndSparseVdb.md)
- [Pressure Blast, Frontier Fluids, 6-Upgrade VFX Particles & 48-Mode Physical Decay](../Frontier/PressureBlastParticlesAnd48ModeDecay.md)
- [Continuum Soft Body, MPM & Aerodynamic Vortex Fields](../Frontier/ContinuumSoftBodyAndAero.md)
- [All-Era Ballistics, Firearms, Explosions & Mott Fragmentation](../../Combat/AllEraBallisticsFirearmsExplosionsAndFragmentation.md)
- [Substrate Materials & Graph Compiler](../../Materials/SubstrateMaterialsAndGraphCompiler.md)
- [Weathering & Frontier Materials 2030](../../Materials/WeatheringAndFrontierMaterials2030.md)
- [Default Hybrid Reflections & Visuals](../../Render/DefaultHybridReflectionsAndVisuals.md)
- [Frontier Lighting, Spectral Caustics & Soft Cached Shadows](../../Render/FrontierLightingAndGi.md)
- [LightStudio & Physical Sky](../../Render/LightStudioAndPhysicalSky.md)
- [Spectral Color & HDR Mastering](../../Color/SpectralColorAndHdrMastering.md)
- [Configuration & Override Manual](../../Core/ConfigAndOverrideManual.md)
