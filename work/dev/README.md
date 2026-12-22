# PRISM Monet 5.4.x Development Layout

Clean, 100% active C++20 and runtime layout in `work/dev/`:

- `m3e/` — `libprism_m3e`: pure C++20 Seed P06 (`Wu → WSMeans → Celebi → Score`), Material 3 Expressive (`SPEC_2025`) / CMF 2026 (`SPEC_2026`, 1/2 seeds) engine, and single-seed triadic functional palettes (`positive = R(+120°)·error`, `warning = error + positive`, zero hardcoded colors).
- `rmcc/` — `libprism_rmcc`: RMCC v2 conservative WCAG 2.2 guarantor on continuous `TonalPalette` (`T0..T100`) implementing the KDE 5.3.10 semantic grammar (including full Selection palette).
- `seed/` — `prism-seed-5.x`: wallpaper loader (PNG/JPEG/static WebP/SVGZ + exact `PRISM-COLOR` descriptor) and Seed P06 CLI/GUI wrapper.
- `bridge/` — `prism-monet-translator` (`translator/generate_m3e.cpp` + `adapter/kde_colors.cpp` + shared `extraction.cpp`, supporting `--image --json-stdout` and persistent `--batch-jsonl` worker), standalone KDE color adapter, and Wayland observer (`native_observer.cpp`).
- `wallpaper/native/` — KPackage/static wallpaper resolver (`PackageFinder` adaptation).
- `live/` — `prism-monet-bin` systemd user daemon (`org.kde.image` incl. `#day-night` via `KNightTime`, `org.kde.slideshow` 1 Hz probe, `org.kde.color`, `org.kde.tiled`, `org.kde.potd`, `org.kde.haenau`), in-process atomic catalog (`catalogo.py`), prewarm (`prewarm.py`), and isolated `Q02–Q06` test suite.

## Building & Running Unit Tests (Pure C++20, Zero KDE/Qt Required)

```sh
cmake -S work -B /tmp/prism-unit -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DPRISM_BUILD_DESKTOP=OFF
cmake --build /tmp/prism-unit
ctest --test-dir /tmp/prism-unit --output-on-failure
```

## Building Full Desktop Runtime & Portable Arch Packages

```sh
./packaging/prism-monet/build.sh /tmp/prism-build /tmp/prism-out
```

See the root [`README.md`](../../README.md) ([Italiano](../../README.it.md) | [Español](../../README.es.md)) and [`.github/workflows/build-arch.yml`](../../.github/workflows/build-arch.yml) for the full CI and `Q02–Q06` verification pipeline.
