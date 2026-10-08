# OptiCore — Requirements & Success Metrics (Roadmap Phase 3)

## Status of this document

Platform target is **not yet decided** — deliberately deferred until real
images have been run through the Month 1 pipeline and it's clear whether
the bottleneck is correction quality, speed, or something else. This doc
defines what's decidable now (quality metrics, functional scope) and
flags what depends on that decision (latency budget, memory footprint).

---

## 1. Functional requirements — what OptiCore must do

These don't depend on target platform; they follow from the deck's core
pitch (drop-in stage before OpenCV, zero required downstream changes).

| # | Requirement | Status |
|---|---|---|
| F1 | Accept a raw frame, return a corrected frame in the same format (no shape/channel changes) | ✅ (`Compensator::process`) |
| F2 | Correct sensor black-level offset | ✅ (`OpticalCalibration`) |
| F3 | Correct global color cast (white balance) | ✅ (`OpticalCalibration`, gray-world) |
| F4 | Correct spatially-varying / uneven lighting | ✅ (`ReflectanceEstimation`) |
| F5 | Correct global under/over-exposure | ✅ (`IlluminationEstimation`) |
| F6 | Reduce glare / specular highlights | ⬜ not built — different physical model (dichromatic reflection), see literature survey §4 |
| F7 | Run as a pipeline of independently toggleable stages | ✅ (`CompensationStage` interface) |
| F8 | Consume `cv::Mat` / integrate with an OpenCV pipeline | ⬜ Month 2 |
| F9 | Run as a ROS node | ⬜ Month 2 |
| F10 | Degrade gracefully on frames that don't actually need correction (don't damage a well-lit, well-balanced frame) | ⬜ not yet tested — real risk, see §3 |

---

## 2. Quality success metrics — decidable now, platform-independent

The core question a metric needs to answer: **did compensation help, or
did it just change the image?** Two kinds of evidence, both worth having:

### 2a. Signal-level metrics (cheap, run today on any test image)
- **Channel-mean spread** (already used in the reflectance test): max − min
  of R/G/B means. Target: post-correction spread should be materially
  lower than pre-correction on any frame with an obvious color cast.
- **Local contrast preserved**: high-frequency detail (edges, texture)
  should survive correction, not get flattened along with the illumination
  gradient. The reflectance test's "stripe contrast" check is a first pass
  at this — needs a sharper metric once real images are in (e.g. gradient
  magnitude before/after, not just a fixed pair of column bands).
- **No clipping introduced**: corrected frame shouldn't push more pixels
  to 0 or 255 than the original had, except where correction genuinely
  recovers detail that was already lost.

### 2b. Downstream-task metric (the one that actually matters — see literature survey §5)
- **mAP on a real object detector, before vs. after compensation**, on a
  low-light/degraded dataset. This is the ExDark + YOLO methodology from
  the literature survey — it directly tests OptiCore's actual claim
  ("compensating the signal helps downstream vision"), not just whether
  the image looks nicer to a human.
- Not feasible this week (needs a detector + labeled data), but worth
  planning for as the real Month-2/3 validation, not an afterthought.

### 2c. Regression guard (do no harm)
- Run the pipeline on a frame that's **already well-exposed and
  color-balanced** and confirm it comes out close to unchanged. Nothing
  in the current test suite checks this — it's a real gap. A
  compensator that "fixes" scenes that were never broken is a net
  negative for a drop-in stage.

---

## 3. What depends on the platform decision (deferred)

Once real-image testing points toward a platform, these get filled in:

| Metric | Desktop | Embedded (Jetson/RPi) | ROS robot |
|---|---|---|---|
| Target latency per frame | Loose — "fast enough to iterate on" | Needs a real number (e.g. ≤33ms for 30fps) | Same as embedded, plus messaging overhead |
| Memory footprint ceiling | Not a constraint | Real constraint — board RAM is limited | Same as embedded |
| Power budget | N/A | Matters if battery-powered | Matters if battery-powered |
| Acceptable Month 3 acceleration work | Probably none needed | SIMD/GPU likely required | SIMD/GPU + real-time messaging |

**Recommendation:** don't guess these numbers now. Decide after Month 1
validation, per your call — but revisit this table explicitly at that
point rather than letting it default to "whatever's easiest," since it
changes how much Month 3 (Acceleration) work is actually necessary.

---

## 4. Known open risks (from literature survey + code review)

1. **Gray-world white balance will likely fail on scenes with one
   dominant non-neutral color** (documented failure mode, not
   speculation — see literature survey §2). Real test images should
   include at least one such scene deliberately, to see how badly.
2. **No "do no harm" test exists yet** (§2c above) — should be added to
   the test suite before more modules get built on top of the current
   three.
3. **Single-scale Retinex vs. multi-scale** — current `ReflectanceEstimation`
   is single-scale; real images may reveal the dynamic-range/detail
   trade-off the literature describes, at which point multi-scale is the
   documented fix, not a guess.

## Update — real-image validation (post Month 1)

Ran all three Month-1 modules against 9 real phone photos (extreme
low-light, one badly overexposed frame, real warm-light color casts, a
few monochrome images). Findings:

- **Fixed:** near-total-black frames (mostly sensor noise floor, no real
  content) were getting amplified into gray fog by both
  `ReflectanceEstimation`'s min/max normalization and
  `IlluminationEstimation`'s gamma boost — neither could tell noise from
  signal. Both now measure the input's real luminance spread (stddev)
  and scale down correction when there's nothing real to recover.
  Verified: a real near-black test frame that previously got amplified to
  mean 128.9 now correctly stays at mean 0.8, matching its raw value.
- **Confirmed, not yet fixed:** gray-world white balance overcorrects
  scenes lit by genuinely warm light (not a sensor color-cast error) —
  seen directly on 3 real photos with warm indoor/flashlight lighting.
  Matches the documented gray-world failure mode from the literature
  survey. Still open.
- **Confirmed, not a bug:** an overexposed frame with ~25% of pixels
  fully clipped (255) came back with 0% clipping and no *new* clipping
  introduced — but detail in the originally-blown areas can't be
  recovered, since a saturated sensor pixel has no information left.
  Physical limitation, not something software can fix after the fact.
- **Still open:** the "do no harm" regression test (§2c) hasn't been
  written yet, despite now having real evidence for why it matters.

## Update — shared confidence architecture

Per-stage noise guards caused a real bug: ReflectanceEstimation flattening
a strong local light source legitimately reduces frame contrast, which
then fooled IlluminationEstimation's own guard into under-correcting.
Fixed by computing signal confidence ONCE per pipeline run (from the
original input, in `opticore/signal.hpp`), and threading it through every
stage via `CompensationStage::apply(frame, confidence)`. Verified against
all 9 real test photos: noise-floor frame stays dark, real dark scenes
recover most of their correction. Remaining gap on very dark scenes
(mean<~10) traced to the existing gamma clamp (0.3-3.0), not a new bug.

## Update — Low-Light Enhancement (Phase 14)

Bilateral-style denoiser, strength scaled to frame darkness. On a real
grainy dark photo (calibration + denoise only, no exposure amplification),
patch stddev dropped 7.9 -> 6.9 -- a real but modest reduction. Current
defaults (radius=2, sigma_range=25) are conservative to protect real edges;
worth revisiting if noise is still visible after AdaptiveExposure amplifies
the frame further downstream.

## Update — OpenCV bridge (Phase 15) + full pipeline check

Bridge code (BGR<->RGB conversion) was written without OpenCV available.
**Now verified** against OpenCV 5.0.0 (MSYS2 UCRT64, Windows):
`opencv/tests/test_bridge_manual.cpp` passes the numeric round-trip, and
its colour-patch PNG shows red/green/blue left to right, so the
channel-order swap is correct. `webcam_demo.cpp` compiles and links.

Ran all 5 algorithm stages combined (calibration, low-light enhancement,
reflectance, glare reduction, adaptive exposure) on real photos for the
first time -- no crashes, noise guard still holds on the near-black frame.
Confirmed: stages compound, so a frame passing through all 5 needs a
higher max_gain on AdaptiveExposure than a shorter pipeline to reach the
same target brightness. Tune per-deployment rather than assuming defaults
transfer from a shorter test pipeline.
