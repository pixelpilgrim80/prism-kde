# PRISM Monet 5.3.9 Development Layout

Active C++20 and runtime component trees in `work/dev/`:

- `m3e/` — `libprism_m3e`: native C++20 Seed P06 (`Wu → WSMeans → Celebi → Score`), Material 3 Expressive (`SPEC_2025`) / CMF 2026 (`SPEC_2026`, 1/2 seeds) engine, and single-seed triadic functional palettes (`positive = R(+120°)·error`, `warning = error + positive`, zero hardcoded colors).
- `rmcc/` — `libprism_rmcc`: RMCC v2 conservative WCAG 2.2 guarantor on continuous `TonalPalette` (`T0..T100`) implementing the KDE 5.3.5 semantic grammar.
- `seed/` — `prism-seed-5.x`: wallpaper image loader and Seed P06 CLI wrapper.
- `bridge/` — `prism-monet-translator` (`translator/generate_m3e.cpp` + `adapter/kde_colors.cpp`), KDE color adapter, and Wayland observer.
- `wallpaper/` — KPackage/static wallpaper resolver (`PackageFinder` adaptation).
- `live/` — `prism-monet-bin` systemd user daemon, atomic catalog (`catalogo.py`), prewarm (`prewarm.py`), and isolated `Q02–Q06` test suite.
- `classic/` and `material/` — preserved historical 5.2 reference baselines (disabled in default 5.3.x production builds via `-DPRISM_BUILD_CLASSIC=OFF -DPRISM_BUILD_RMCC=OFF`).

## Building & Running Unit Tests (C++20, no KDE session touched)

```sh
cmake -S work -B /tmp/prism-unit -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
  -DPRISM_BUILD_CLASSIC=OFF -DPRISM_BUILD_M3E=ON -DPRISM_BUILD_RMCC=OFF \
  -DPRISM_BUILD_KDE=OFF -DPRISM_BUILD_SEED=OFF \
  -DPRISM_BUILD_TRANSLATOR=OFF -DPRISM_BUILD_LIVE=OFF
cmake --build /tmp/prism-unit
ctest --test-dir /tmp/prism-unit --output-on-failure
```

## Building Portable Arch Packages

```sh
./packaging/prism-monet/build.sh /tmp/prism-build /tmp/prism-out
```

See the root [`README.md`](../../README.md) ([Italiano](../../README.it.md) | [Español](../../README.es.md)) and [`.github/workflows/build-arch.yml`](../../.github/workflows/build-arch.yml) for the full CI and `Q02–Q06` verification pipeline.
