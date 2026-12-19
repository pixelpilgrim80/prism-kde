# Third-Party Notices & Attributions

**PRISM Monet for KDE Plasma 6** is distributed under the **GNU General Public License v3.0 or later (`GPL-3.0-or-later`)** (see [`LICENSE`](LICENSE)).

This repository includes or adapts algorithms and components from the following open-source projects, each retaining its original copyright and license notices:

## 1. KDE Plasma — Wallpaper PackageFinder
- **Source**: KDE Plasma `wallpapers/image/plugin/finder/packagefinder.cpp`
- **Copyright**:
  - `SPDX-FileCopyrightText: 2007 Paolo Capriotti <p.capriotti@gmail.com>`
  - `SPDX-FileCopyrightText: 2022 Fushan Wen <qydwhotmail@gmail.com>`
- **License**: `GPL-2.0-or-later` (combined and distributed under `GPL-3.0-or-later`; original GPL-2.0 text also preserved in `work/dev/bridge/GPL-2.0-or-later.txt`)
- **Used in**: `work/dev/wallpaper/native/` (`path_resolver.cpp`, `plasma_default_wallpaper.cpp`) and `work/dev/bridge/native_observer.cpp`.

## 2. Google Material Color Utilities
- **Upstream**: <https://github.com/material-foundation/material-color-utilities>
- **Copyright**: Google LLC and contributors
- **License**: `Apache-2.0` (full text in [`work/dev/material/LICENSE`](work/dev/material/LICENSE), notice in [`work/dev/material/NOTICE`](work/dev/material/NOTICE))
- **Used in**: `work/dev/material/` and C++20 color math/palette algorithms (`HCT`/`CAM16`, `TonalPalette`, `DynamicColor`, `TonalSpot`, 2021/2025 specifications) implemented in `work/dev/classic/`.
- **Disclaimer**: PRISM Monet is an independent community project and is not an official Google or KDE product.

## 3. System Runtime Libraries (Dynamically Linked)
Qt 6 (`LGPL-3.0-only` / `GPL-3.0-only`), KDE Frameworks 6 (`LGPL-2.0-or-later` / `GPL-2.0-or-later`), and Plasma libraries are linked dynamically against system-installed packages and retain their respective upstream licenses.
