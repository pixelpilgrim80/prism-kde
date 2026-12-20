# Third-Party Notices & Attributions

**PRISM Monet for KDE Plasma 6** is distributed under the **GNU General Public License v3.0 or later (`GPL-3.0-or-later`)** (see [`LICENSE`](LICENSE)).

This repository includes or adapts algorithms and components from the following open-source projects, each retaining its original copyright and license notices. All third-party licenses listed below are legally compatible with redistribution under `GPL-3.0-or-later`.

## 1. KDE Plasma — Wallpaper PackageFinder
- **Source**: KDE Plasma `wallpapers/image/plugin/finder/packagefinder.cpp`
- **Copyright**:
  - `SPDX-FileCopyrightText: 2007 Paolo Capriotti <p.capriotti@gmail.com>`
  - `SPDX-FileCopyrightText: 2022 Fushan Wen <qydwhotmail@gmail.com>`
- **License**: `GPL-2.0-or-later` (combined and distributed under `GPL-3.0-or-later`; original GPL-2.0 text preserved in [`work/dev/bridge/GPL-2.0-or-later.txt`](work/dev/bridge/GPL-2.0-or-later.txt))
- **Used in**: `work/dev/wallpaper/native/` (`path_resolver.cpp`, `plasma_default_wallpaper.cpp`) and `work/dev/bridge/native_observer.cpp`.

## 2. Google Material Color Utilities
- **Upstream**: <https://github.com/material-foundation/material-color-utilities>
- **Copyright**: Google LLC and contributors
- **License**: `Apache-2.0` (full license text in [`work/dev/material/LICENSE`](work/dev/material/LICENSE), upstream notice in [`work/dev/material/NOTICE`](work/dev/material/NOTICE))
- **Used in**:
  - `work/dev/m3e/` — native C++20 implementation of `Wu`/`WSMeans`/`Celebi`/`Score`, `HCT`/`CAM16`, `Blend.harmonize`, `TonalPalette`, Material 3 Expressive (`SPEC_2025`: `Neutral`, `TonalSpot`, `Expressive`, `Vibrant`) and `CMF` (`SPEC_2026`, 1/2 seeds), aligned to upstream commit `e7dd2e6b54aa`;
  - legacy `work/dev/classic/` and `work/dev/material/`.
- **Original PRISM extensions (`GPL-3.0-or-later`)**: the single-seed triadic vector derivation of functional palettes (`positive = R(+120°)·error`, `warning = error + positive`), the KDE `5.3.9` semantic translator (`work/dev/bridge/adapter/kde_colors.cpp`), and the `RMCC v2` contrast guarantor (`work/dev/rmcc/`) are original PRISM Monet components licensed under `GPL-3.0-or-later`.
- **Disclaimer**: PRISM Monet is an independent community project and is not an official Google or KDE product.

## 3. OKLab Perceptual Color Space Formulas
- **Author**: Björn Ottosson (<https://bottosson.github.io/posts/oklab/>)
- **License**: `MIT` / Public Domain
- **Used in**: descriptive perceptual distance metric (`ΔE OKLab × 100`) in `work/dev/rmcc/` and legacy `work/dev/material/`.

## 4. System Runtime Libraries (Dynamically Linked)
Qt 6 (`LGPL-3.0-only` / `GPL-3.0-only`), KDE Frameworks 6 (`LGPL-2.0-or-later` / `GPL-2.0-or-later`), and Plasma libraries are linked dynamically against system-installed packages and retain their respective upstream licenses.
