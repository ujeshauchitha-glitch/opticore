# OptiCore Roadmap — 40 Phases

Expands the four-year roadmap (Foundations → Integration → Acceleration →
Impact) into 10 concrete phases per year. Same structure and themes as the
deck — just broken down to a size you can actually pick up and start on.

Status legend: ✅ done in this session · ⏳ next up · ⬜ not started

## 4-Month Software Sprint (active target)

Software-only compression of Phases 1-25 + 30, ~18 phases in 4 months.
RISC-V (26-27) and FPGA (28-29) are deliberately cut from this window —
IIC hardware access removes the *access* blocker but not the board
bring-up time, so they're follow-on work once the software core is proven,
not part of this sprint.

| Month | Phases | Focus |
|---|---|---|
| 1 | 9 (+ wrap 4-8, 10) | Finish Foundations — Reflectance Estimation is the only gap |
| 2 | 11-18 | Integration — remaining modules, OpenCV bridge, ROS packaging |
| 3 | 21-25 | Software acceleration — profiling, SIMD, GPU prototype (no board work) |
| 4 | 30 | Benchmark suite + validate against 1-2 real use cases end-to-end |

## Year 1 — Foundations

| # | Phase | Status |
|---|---|---|
| 1 | Literature survey — illumination & reflectance estimation | ✅ (`docs/LITERATURE_SURVEY.md`) |
| 2 | Literature survey — low-light enhancement & glare removal | ✅ (`docs/LITERATURE_SURVEY.md`) |
| 3 | Define requirements & success metrics (latency budget, target platforms) | ✅ (platform TBD, pending Month 1 real-image validation — see docs/REQUIREMENTS.md) |
| 4 | SDK architecture — module boundaries & stage interface | ✅ |
| 5 | SDK architecture — public API surface (`Compensator`, `Image`) | ✅ |
| 6 | Core `Image`/frame data structures + minimal I/O | ✅ |
| 7 | Optical Calibration module v1 (black level, white balance) | ✅ |
| 8 | Illumination Estimation module v1 (+ adaptive exposure) | ✅ |
| 9 | Reflectance Estimation module v1 | ✅ |
| 10 | Core library integration test & Year 1 review | ✅ Month 1 complete — see caveats below |

## Year 2 — Integration

| # | Phase | Status |
|---|---|---|
| 11 | Adaptive Exposure as a standalone, tunable stage | ✅ |
| 12 | Spectral Normalization module | ✅ |
| 13 | Glare Reduction module | ✅ |
| 14 | Low-Light Enhancement module | ✅ (v1, modest — see requirements doc) |
| 15 | OpenCV bridge — `cv::Mat` ↔ `opticore::Image` conversion layer | ✅ verified (OpenCV 5.0.0, round-trip + RGB/BGR order checked) |
| 16 | OpenCV pipeline integration examples | ✅ (`opencv/examples/webcam_demo.cpp`) |
| 17 | ROS node packaging | ✅ written, ⚠️ unverified — no ROS2 in this sandbox |
| 18 | ROS message/topic integration | ✅ (topics + tuning params configurable via launch file, same caveat as 17) |
| 19 | Physical robot test rig setup | ⬜ |
| 20 | Real robotics demo validation & Year 2 review | ⬜ |

## Year 3 — Acceleration

| # | Phase | Status |
|---|---|---|
| 21 | Profiling & bottleneck analysis | ⬜ |
| 22 | SIMD optimization — core calibration kernels | ⬜ |
| 23 | SIMD optimization — estimation stages | ⬜ |
| 24 | GPU acceleration — compute prototype | ⬜ |
| 25 | GPU acceleration — production integration | ⬜ |
| 26 | RISC-V toolchain setup & cross-compilation | ⬜ |
| 27 | RISC-V port of critical paths | ⬜ |
| 28 | FPGA prototype — architecture design | ⬜ |
| 29 | FPGA prototype — synthesis & testing | ⬜ |
| 30 | Benchmark suite & Year 3 review | ⬜ |

## Year 4 — Impact

| # | Phase | Status |
|---|---|---|
| 31 | Multispectral Fusion module | ⬜ |
| 32 | Dataset curation & standardized benchmarks | ⬜ |
| 33 | Industrial inspection use-case validation | ⬜ |
| 34 | Biomedical / machine-vision use-case validation | ⬜ |
| 35 | Paper writing — core compensation engine | ⬜ |
| 36 | Paper writing — hardware acceleration results | ⬜ |
| 37 | Conference submission & review cycle | ⬜ |
| 38 | Open-source community building (contributors, docs site) | ⬜ |
| 39 | Commercial/startup feasibility evaluation | ⬜ |
| 40 | v1.0 public release & Year 4 review | ⬜ |

## Month 1 (Phases 4–10) — shipped

- `core/include/opticore/image.hpp` — dependency-free `Image` container with PPM I/O
- `core/include/opticore/stage.hpp` — `CompensationStage` interface every module implements
- `core/include/opticore/compensator.hpp` — the `opticore::Compensator` pipeline API
- `algorithms/.../calibration.hpp` — black-level subtraction + gray-world white balance
- `algorithms/.../illumination_estimation.hpp` — luminance estimation + adaptive gamma exposure
- `algorithms/.../reflectance_estimation.hpp` — single-scale Retinex (separable box-blur
  approximation) to flatten spatially-varying lighting while preserving surface detail
- `tests/test_core.cpp` — 7 passing unit tests
- `examples/demo.cpp` — synthetic dark/blue-cast/gradient frame → corrected frame

### Honest caveats going into Month 2

- **Everything is tested on synthetic frames only** — clean gradients and checkerboards,
  not real sensor noise, JPEG artifacts, or actual material reflectance. The first pass
  against real camera footage (Month 2, integration) will likely surface tuning issues.
- **Default parameters (`sigma=40`, `strength=0.7`, `black_level=2`) are reasonable
  guesses, not measured values.** No literature survey (phases 1-2) or requirements
  pass (phase 3) has actually happened yet — skipped to get a working pipeline first.
- **The box-blur edge-bias bug** (illumination estimate biased near frame borders,
  fixed via border-replicate padding) is a reminder that "tests pass" isn't the same
  as "correct" — worth re-checking the other modules' edge behavior too before
  trusting them on real frames.
- Order matters and hasn't been stress-tested: calibration → reflectance → exposure.
  Different real scenes may want a different stage order or feedback between stages.
