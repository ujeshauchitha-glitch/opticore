# OptiCore Literature Survey (Roadmap Phase 1–2)

Covers the four subfields OptiCore's core modules already touch, plus the
robotics-specific evidence that the whole "compensate before the vision
stack" idea actually helps. Organized so each section maps directly onto a
module you're building (or haven't built yet), with an honest note on where
the current implementation aligns with the literature and where it doesn't.

---

## 1. Retinex theory — the theoretical basis for `ReflectanceEstimation`

**Core idea:** an image is the product of illumination (the light hitting a
surface) and reflectance (the surface's intrinsic property). Separate them,
and you can correct the lighting without touching what the object actually
looks like. This is exactly the assumption `reflectance_estimation.hpp` is
built on.

- **Land & McCann's original Retinex** (1970s) proposed the human visual
  system does something like this separation; it's the conceptual root
  everything below builds on.
- **Single-Scale Retinex (SSR)** and **Multi-Scale Retinex (MSR)** — Rahman,
  Jobson & Woodell, *"Multi-scale retinex for color image enhancement,"*
  ICIP 1996; Jobson, Rahman & Woodell, *"A multiscale retinex for bridging
  the gap between color images and human observation of scenes,"* IEEE TIP
  1997. SSR estimates illumination with a single Gaussian low-pass filter
  and subtracts its log from the log image — **this is precisely what
  `ReflectanceEstimation` implements**, just with a box-blur approximation
  instead of a true Gaussian.
- **MSR** runs SSR at multiple blur radii and blends them, trading off
  overall dynamic-range compression against local detail preservation. Our
  module only does single-scale — worth revisiting once you have real
  images and can see whether one `sigma` is actually enough.
- **The known failure mode, straight from Jobson et al. 1997:** the multiscale retinex extension fails to produce good color rendition for images that violate the gray-world assumption that underlies the theory, though pathological gray-world violations are handled successfully once color restoration is added.
  This is directly relevant — see §2.

**Where the current code stands:** implements SSR's essential mechanism
(log-domain illumination subtraction via blur), with a `strength` blend
parameter as a crude guard against over-flattening. Missing: multi-scale
blending, and color restoration for gray-world-violating scenes (a stop
sign against green foliage, say).

---

## 2. Color constancy & white balance — the theoretical basis for `OpticalCalibration`

- **Gray World** — Buchsbaum, *"A spatial processor model for object
  colour perception,"* Journal of the Franklin Institute, 1980. Assumes the average reflectance across a scene's surfaces is achromatic, so the light source color can be estimated directly from the image's average pixel value.
  This is exactly what `OpticalCalibration::gray_world_white_balance`
  implements.
- **White Patch / Max-RGB** — Land, 1977. Assumes the brightest pixel in
  each channel is a perfect white reflector and normalizes to that instead
  of the mean. Opposite failure mode from gray-world: breaks on scenes
  with no genuinely white/bright surface, or a stray specular highlight
  that isn't actually the "true" white point.
- **Shades of Gray** — Finlayson & Trezzi, 2004. Generalizes gray-world and
  white-patch into one Minkowski-norm framework; tuning the norm parameter
  slides between the two behaviors.
- **Gray Edge** — van de Weijer & Gevers, 2005. Estimates the illuminant
  from color *derivatives* at edges instead of raw pixel averages, which
  makes it more robust to scenes dominated by one large uniformly-colored
  surface — exactly the case where plain gray-world breaks.

**Where the current code stands:** pure gray-world, no fallback. The
literature is fairly consistent that gray-world's failure mode is scenes
with large, dominant, non-neutral color regions (a wall of green foliage,
a single-color backdrop). Worth a note in the code and, eventually, a
gray-edge variant as an alternative `OpticalCalibration` mode.

---

## 3. Low-light image enhancement — the basis for `IlluminationEstimation`, and where the field has moved past our approach

- **Classical methods:** histogram equalization, Retinex-based gamma/tone
  mapping (what we implement), multi-exposure fusion.
- **Deep-learning methods** now dominate recent literature: an illumination-enhancement network built on Retinex theory, with a decomposition network splitting the low-light input into initial reflectance and illumination, followed by an enhancement network with dedicated illumination-enhancement and reflectance-denoising sub-modules
  is a representative recent example (2023), reporting sizeable PSNR gains
  over both classical Retinex-Net and other learned baselines on the
  standard LOL benchmark.
- **Benchmark datasets worth knowing about for Month 2+ validation:** LOL
  (paired low/normal-light images), LIME, MEF, NPE — these are the
  standard low-light-enhancement benchmarks, and ExDark (labeled low-light
  object-detection images, see §4) is the one that matters most for
  OptiCore specifically since it measures downstream detection accuracy,
  not just visual quality.

**Where the current code stands:** a single global gamma correction based
on estimated mean luminance — the simplest possible classical approach,
essentially a decades-old baseline. That's fine for a v1 proof of concept,
but it's worth being clear-eyed that the field has moved substantially
past this, and a fair benchmark comparison later should include at least
one classical multi-scale method, not just claim novelty against nothing.

---

## 4. Specular highlight / glare removal — not yet implemented, needed for the "Glare Reduction" module (roadmap phase 13)

This turned out to be a bigger, more mature subfield than the deck's single
slide implies.

- **Physical model:** specular reflection follows the **dichromatic
  reflection model** — observed color = diffuse component (the true
  surface color) + specular component (a scaled copy of the light source
  color). Highlight removal is the problem of separating these two.
- **Classical single-image approaches** rely on chromaticity: iteratively comparing the intensity logarithmic differentiation of an input image against its specular-free counterpart, or propagating information from diffuse regions into specular regions via a bilateral filter
  are two representative early techniques. These need no training data, but
  can produce visual artifacts such as black color blocks, especially on images with achromatic materials or complex illumination.
- **Deep learning approaches** (GANs, encoder-decoder + transformer
  hybrids) now dominate recent work, generally trained on datasets built
  specifically for this task (e.g. the PSD paired specular/diffuse
  dataset).

**Where the current code stands:** nothing yet — this is a real gap, not a
simplification. Glare and specular highlights are a genuinely different
physical phenomenon from the "uneven lighting" problem `ReflectanceEstimation`
targets (dichromatic reflection, not just spatially-varying illumination),
so it isn't something the existing Retinex module happens to cover for
free. Worth treating as its own module with its own literature-informed
design, not an extension of what exists.

---

## 5. The evidence that preprocessing actually helps robotics vision — validating OptiCore's core thesis

This is the section that matters most for justifying the project exists at
all, separate from any single algorithm's merits.

- **Quantitative object-detection evidence:** a 2024 evaluation enhanced the ExDark low-light dataset with several different low-light-enhancement models, then ran YOLOv3 (pretrained on COCO) on the enhanced images, measuring mean average precision as the evaluation metric — their method improved mean AP by at least 0.8 over several other enhancement baselines when used as a detection preprocessing step.
  This is the exact benchmark methodology (enhancement → object detector →
  measure mAP) that would make a convincing OptiCore evaluation, and ExDark
  is the dataset to use for it.
- **SLAM robustness evidence:** DarkSLAM, a visual SLAM system, uses a GAN-based preprocessing module to improve lighting conditions on input images before tracking, evaluated on a custom indoor dataset with varying illumination and motion-capture ground truth — reporting far higher tracking-time reliability on the darkest sequences than existing approaches, which manage only a small fraction of the sequence.
  Separately, a 2024 finding reported that combining adaptive histogram equalization with a dehazing algorithm inside a visual-inertial SLAM pipeline reduced brightness differences from uneven lighting and increased the number of inlier feature matches.
- **The gap this points to:** most of this literature preprocesses *for
  detection or SLAM specifically*, often trained end-to-end for that
  downstream task. OptiCore's pitch — a general, model-agnostic
  compensation layer that helps *any* downstream vision code — is a
  meaningfully different and less-explored framing. That's a genuine
  differentiator worth stating explicitly in your own write-up, not just
  asserting.

---

## 6. Embedded / real-time implementations — relevant to Year 3 (Acceleration), worth knowing about now

- Hines, Rahman, Jobson & Woodell have a series of papers (2004-2006) on
  **DSP and real-time implementations of Retinex** for aerospace vision
  systems — directly relevant prior art for the SIMD/embedded phases later
  in the roadmap, worth digging into properly when Month 3 arrives rather
  than reinventing from scratch.

---

## What this means for the current code, concretely

1. **`OpticalCalibration`'s gray-world white balance has a documented,
   named failure mode** (large dominant-color scenes) — worth a code
   comment now, and a gray-edge fallback later rather than a surprise when
   real footage breaks it.
2. **`ReflectanceEstimation` is single-scale where the literature has
   moved to multi-scale for good reason** (dynamic range vs. detail
   trade-off) — a reasonable v2 target once real images show where
   single-scale falls short.
3. **Glare/specular removal is a real, separate module to design**, not a
   side effect of what's already built — dichromatic reflection modeling
   is a different physical assumption than Retinex's illumination/
   reflectance split.
4. **ExDark + a YOLO mAP benchmark is the single most credible evaluation
   you could run** — it directly tests OptiCore's actual claim (does
   compensating the signal help a real downstream vision task) rather than
   just visual before/after comparison.

## References (for your report's bibliography)

- Buchsbaum, G. (1980). *A spatial processor model for object colour
  perception.* Journal of the Franklin Institute, 310(1), 1-26.
- Land, E.H. (1977). *The retinex theory of color vision.* Scientific
  American.
- Finlayson, G.D. & Trezzi, E. (2004). *Shades of gray and colour
  constancy.* Color Imaging Conference.
- van de Weijer, J. & Gevers, T. (2005). *Color constancy based on the
  gray-edge hypothesis.*
- Rahman, Z., Jobson, D.J. & Woodell, G.A. (1996). *Multi-scale retinex
  for color image enhancement.* ICIP.
- Jobson, D.J., Rahman, Z. & Woodell, G.A. (1997). *A multiscale retinex
  for bridging the gap between color images and the human observation of
  scenes.* IEEE Transactions on Image Processing, 6(7), 965-976.
- (2023). *A depth iterative illumination estimation network for
  low-light image enhancement based on retinex theory.* Scientific
  Reports. https://www.nature.com/articles/s41598-023-46693-w
- (2024). *GLARE: Low Light Image Enhancement via Generative Latent
  Feature based Codebook Retrieval.* https://arxiv.org/pdf/2407.12431
- (2022). *DarkSLAM: GAN-assisted Visual SLAM for Reliable Operation in
  Low-light Conditions.* https://arxiv.org/pdf/2206.02199
- (2025). *NeRF-Enhanced Visual-Inertial SLAM for Low-Light Underwater
  Sensing.* https://www.mdpi.com/2077-1312/14/1/46
- (2023). *Towards High-Quality Specular Highlight Removal by Leveraging
  Large-Scale Synthetic Data.* https://arxiv.org/pdf/2309.06302
