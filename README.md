# OptiCore

**Making optical sensing adaptive — before AI.**

An adaptive optical compensation layer that sits between the camera and
OpenCV/vision code, correcting glare, low light, and color-cast reflectance
*before* any detection or SLAM model sees a pixel. See `docs/ROADMAP.md` for
the full 40-phase plan.

## Quick start

```bash
make          # builds demo + runs unit tests
./demo        # generates a synthetic degraded frame, corrects it,
              # writes raw_frame.ppm and corrected_frame.ppm
```

Three lines to a corrected frame:

```cpp
#include "opticore/compensator.hpp"
#include "opticore/algorithms/calibration.hpp"
#include "opticore/algorithms/illumination_estimation.hpp"

opticore::Compensator compensator;
compensator.add_stage(std::make_unique<opticore::OpticalCalibration>());
compensator.add_stage(std::make_unique<opticore::IlluminationEstimation>());

opticore::Image corrected = compensator.process(raw_frame);
```

## Layout

```
opticore/
  core/            the compensation engine — Image, Compensator, Stage
  algorithms/       individual optical modules (calibration, illumination, ...)
  opencv/           OpenCV bindings (Year 2 — not started)
  ros/              ROS node packaging (Year 2 — not started)
  datasets/         evaluation datasets (Year 4)
  benchmarks/       standardized benchmarks (Year 3-4)
  examples/         demo.cpp — synthetic end-to-end pipeline
  tests/            unit tests, zero external test-framework dependency
  hardware/
    fpga/           FPGA prototype (Year 3)
    riscv/          RISC-V port (Year 3)
  docs/
    ROADMAP.md      the 40-phase plan
```

## Status

Phases 4–8 and 10 of the roadmap are implemented and tested (core data
structures, the `Compensator` API, calibration, and illumination
estimation). Next up: **Phase 9 — Reflectance Estimation**.
