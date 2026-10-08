# OptiCore — Project Context Prompt

Copy-paste this into a new conversation (AI or human) to bring them up to
speed on the project without re-explaining everything from scratch.

---

## What this is

OptiCore is an adaptive optical compensation library, written in C++17,
core deliberately dependency-free. It sits between a camera and whatever
vision code follows it (OpenCV, ROS, an object detector), correcting
glare, low light, uneven illumination, and color cast *before* that
downstream code ever sees the frame — instead of every vision model
having to be individually robust to bad lighting.

Pitch: "Making optical sensing adaptive — before AI."

## Where it stands right now

**Phase 18 of 40 total, done.** (Phases 1-18 straight through, no gaps —
all of Year 1 "Foundations" and Year 2 "Integration" from the original
4-year roadmap.) That's also **phases 1-18 of the 25-phase, 4-month
software sprint** the person is actually working toward — so 18/25 there,
7 phases left (21-25 acceleration, 30 benchmarking; 19-20 and 26-29 were
cut from the sprint's scope, see below).

Concretely built and tested:

- `core/`: `Image` (dependency-free RGB container, PPM I/O), `Compensator`
  (the pipeline runner), `CompensationStage` (interface every module
  implements), `signal.hpp` (shared noise-vs-signal confidence estimator)
- `algorithms/`: 7 modules — `OpticalCalibration` (black-level + gray-world
  white balance), `ReflectanceEstimation` (single-scale Retinex, flattens
  uneven lighting), `IlluminationEstimation` + `AdaptiveExposure` (two
  different global-exposure approaches, gamma vs. linear gain),
  `GlareReduction` (dichromatic-model specular highlight suppression),
  `LowLightEnhancement` (bilateral denoising, scaled to frame darkness),
  `SpectralNormalization` (fixed color-correction matrix, currently
  identity/no-op — needs a real per-sensor calibration to do anything)
- `opencv/`: bridge (`cv::Mat` <-> `opticore::Image`) + example — **verified**
  against OpenCV 5.0.0 (numeric round-trip + visual RGB/BGR check)
- `ros/opticore_ros/`: ROS2 node wrapping the pipeline — **written but
  unverified**, no ROS2 in that sandbox either
- 20 unit tests, all passing, plus validation against 11 real phone
  photos (not just synthetic test images)

## Known limitations (real, not hypothetical — found via actual testing)

1. **Gray-world white balance overcorrects scenes lit by genuinely
   colored light** (confirmed on a real photo of a warm flashlight
   scene) — it can't distinguish "sensor got the white balance wrong"
   from "the light is actually orange." Works fine on scenes that
   really are near-neutral (confirmed on a plain wall photo).
2. **Gamma-based exposure correction under-corrects very dark scenes**
   (mean luminance <~10) due to a physically-motivated clamp; the
   separate `AdaptiveExposure` (linear gain) module was built partly to
   work around this, with a tunable `max_gain`.
3. **Multi-stage compounding**: running all 5 correction stages together
   needs a higher `max_gain` than a shorter pipeline to reach the same
   target brightness, since earlier stages (denoising, reflectance) each
   shave a bit off the frame's mean before exposure correction runs.
4. **OpenCV bridge: resolved.** BGR/RGB order was checked by eye against
   `opencv/tests/test_bridge_manual.cpp`'s output and is correct.
5. **Glare reduction and low-light denoising are v1 heuristics**, not
   the deep-learning or dichromatic-model methods the literature survey
   (`docs/LITERATURE_SURVEY.md`) documents as current best practice —
   documented as a deliberate scope choice, not an oversight.

## What's left in the 4-month sprint

Phases 21-25 (software acceleration: profiling, SIMD, GPU prototype —
no FPGA/RISC-V, those are cut from this sprint since they're real
hardware-bringup projects) and phase 30 (benchmark suite + validation
against 1-2 real use cases end-to-end).

## Key docs in the repo

- `docs/ROADMAP.md` — full 40-phase plan + what's done
- `docs/REQUIREMENTS.md` — success metrics + every finding from real-image
  testing, in chronological order
- `docs/LITERATURE_SURVEY.md` — the academic grounding (Retinex, color
  constancy, low-light enhancement, specular removal, plus evidence that
  this kind of preprocessing measurably helps downstream detection/SLAM)
- `README.md` — quick start, repo layout

## How to help

If continuing development: check `docs/ROADMAP.md` for the next
unstarted phase, and `docs/REQUIREMENTS.md`'s "known open risks" section
before adding new modules on top of existing ones. If reviewing/critiquing:
the honest weak points are the unverified ROS2 node and the
v1-heuristic nature of glare/denoising (#5) — everything else has been
tested against real data, not just synthetic frames.
