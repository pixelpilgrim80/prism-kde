# PRISM Monet for KDE Plasma 6

**English** | **[Italiano](README.it.md)**

**PRISM Monet** automatically generates and applies Material 3 Expressive / Monet color schemes (**PRISM Monet Light** and **PRISM Monet Dark**) derived from the active static wallpaper on **KDE Plasma 6 (Wayland)**, while strictly preserving user manual choices.

## Philosophy & Architecture

Android Material and KDE Plasma speak two different chromatic languages: Material models mobile/ChromeOS surfaces and component intent (`primary`, `surface_container_high`, `inverse_surface`, `on_surface_variant`, etc.), whereas KDE Plasma models desktop widgets through seven semantic container groups (`Window`, `View`, `Button`, `Selection`, `Tooltip`, `Complementary`, `Header` × Active/Inactive) plus `WM` (172 color keys).

PRISM Monet does not blindly copy RGB values: it performs a **pure C++20 semantic translation of color roles** (zero Java/Kotlin runtime dependencies) that preserves Material's visual meaning, hierarchy, and WCAG 2.2 readability in KDE Plasma 6:

```text
Wallpaper (Wayland / KPackage)
   └─▶ PRISM Seed P06 (Wu → WSMeans 64-bit → Celebi → Score, C++20)
         └─▶ Material 3 Expressive / CMF 2026 Engine (libprism_m3e, C++20)
               ├─ 5 modern Google schemes (Expressive [default], TonalSpot, Neutral, Vibrant, CMF 1/2-seed)
               └─ Single-seed triadic functional palettes (zero hardcoded colors: p_G = R(+120°)·p_R, p_Y = p_R + p_G)
                     └─▶ KDE 5.3.9 Semantic Role Translator + RMCC v2 (libprism_rmcc, T0..T100 WCAG 2.2)
                           └─▶ Atomic SHA-256 Catalog + Live Controller (D-Bus, Prewarm, User Sovereignty)
```

### Material 3 Expressive → KDE Plasma 6 Semantic Grammar (`5.3.9`)

| KDE Context | Active | Inactive | Semantic Intent |
| :--- | :--- | :--- | :--- |
| **`Colors:Window`** | `surface` / `on_surface` | `surface` / `on_surface_variant` | Base window canvas |
| **`Colors:View`** | `surface_container_lowest` / `on_surface` | `surface_container_lowest` / `on_surface_variant` | Content views & lists (`BackgroundAlternate = surface_container_low`) |
| **`Colors:Header` & `WM`** | `surface_container_high` / `on_surface` | `surface` / `on_surface_variant` | Clear surface separation between active and inactive windows |
| **`Colors:Button`** | `surface_container_high` / `on_surface` | `surface_container` / `on_surface_variant` | Neutral elevated controls, zero collision with inactive selection |
| **`Colors:Selection`** | `primary` / `on_primary` | `secondary_container` / `on_secondary_container` | Crisp active selection + tonal inactive selection |
| **`Colors:Tooltip`** | `inverse_surface` / `inverse_on_surface` | `inverse_surface` / `opposite.on_surface_variant` | Native Material inverse tooltip (`ForegroundLink = inverse_primary`) |
| **`Colors:Complementary`** | Light: `inverse_surface` · Dark: `surface_container_highest` | Light: `inverse_surface` · Dark: `surface_container_highest` | Contrasting dark panels in Light mode; elevated dark (never white) in Dark mode |
| **Functional states** | `positive` (green), `warning` (amber), `error` (red) | Same single-seed triad | Pure vector law from `error` (`+120°`, `p_R+p_G`, zero hardcoded colors), ≥ 4.5:1 AA by `RMCC v2` |

## Key Features

- **100% C++20 Chromatic Core**: bit-exact parity with Google Material Color Utilities (`576/576` combinations = `33,984/33,984` roles verified against upstream Kotlin) plus `RMCC v2` conservative WCAG 2.2 guarantor operating directly on continuous `TonalPalette` (`T0..T100`).
- **Atomic Digest Catalog & Background Prewarm**: caches Light/Dark pairs by wallpaper SHA-256 and `recipe_id` (`static-<sha256>`). Pre-catalogs the wallpaper gallery at low priority (`nice 19`, `ionice -c 3`) only after the active wallpaper is `READY`, with immediate preemption (`INTERACTIVE > PREWARM`) on wallpaper switch.
- **Responsive & Low Overhead**:
  - Hooks `org.kde.plasmashell` over D-Bus (`wallpaperChanged`) + `QFileSystemWatcher` on `~/.config/kdeglobals` (~350 ms response on color scheme switch).
  - Adaptive safety polling (`30 s` idle when D-Bus is connected, `5 s` during transitions; configurable via `PRISM_MONET_POLL_MS`).
- **User Sovereignty & Resilience**:
  - If another color scheme (e.g. Breeze) is selected, PRISM updates `PrismMonetLight` / `PrismMonetDark` slots without touching `kdeglobals`.
  - Manual user edits (`MANUAL_CHANGE_PRESERVED`) remain protected indefinitely with no TTL (see [CONTRATTO-STATO.md](work/dev/live/CONTRATTO-STATO.md)).
  - Atomic writes with `fsync`, automatic quarantine of corrupt records (`.quarantine/`), crash reconciliation on startup, and clean `--restore`.
- **Automatic Startup**: systemd user unit `prism-monet.service` enabled on `graphical-session.target`.

> **Current scope**: static wallpapers (local images and static KPackages). `DayNight` wallpaper support and interactive variant/contrast selection (`5.4.0` / `6.0.0`) are planned for upcoming releases.

---

## Installation

### 1. Arch Linux / CachyOS / EndeavourOS (`.pkg.tar.zst`)

#### From prebuilt universal `x86-64-baseline` packages (GitHub Actions / Releases)
```bash
sudo pacman -U \
  prism-monet-runtime-<ver>-x86_64.pkg.tar.zst \
  prism-monet-live-<ver>-x86_64.pkg.tar.zst
systemctl --user daemon-reload
systemctl --user start prism-monet.service
```
`prism-monet-live` automatically enables `prism-monet.service` for future graphical sessions (`systemctl --global enable prism-monet.service`).

#### Build locally from source
```bash
./packaging/prism-monet/build.sh /tmp/prism-build /tmp/prism-out
sudo pacman -U /tmp/prism-out/prism-monet-runtime-*.pkg.tar.zst /tmp/prism-out/prism-monet-live-*.pkg.tar.zst
systemctl --user daemon-reload
systemctl --user start prism-monet.service
```
> **Note for redistributable binary packages**: to guarantee universal `x86-64-baseline` compatibility, build packages on a standard Arch toolchain (e.g. `archlinux:base-devel` container or `extra-x86_64-build` — see [`.github/workflows/build-arch.yml`](.github/workflows/build-arch.yml)). CachyOS `x86_64_v3`/`v4` hosts link system CRT objects that mark binaries as `x86-64-v3`.

### 2. Other Linux Distributions (Generic CMake, KDE Plasma 6)

Build dependencies: `cmake >= 3.28`, `ninja`, `g++` (C++20), `extra-cmake-modules`, `vulkan-headers`, `qt6-base`, `qt6-declarative`, `kconfig`, `libkscreen`, `kpackage`, `kcoreaddons`, `libplasma`, `python3`, `util-linux` (`ionice`).

```bash
cmake -S work -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/usr \
  -DPRISM_MONET_RELEASE=5.3.9 \
  -DBUILD_TESTING=OFF \
  -DPRISM_BUILD_CLASSIC=OFF \
  -DPRISM_BUILD_M3E=ON \
  -DPRISM_BUILD_RMCC=OFF \
  -DPRISM_BUILD_KDE=OFF \
  -DPRISM_BUILD_SEED=ON \
  -DPRISM_BUILD_TRANSLATOR=ON \
  -DPRISM_BUILD_LIVE=ON
cmake --build build
sudo cmake --install build --component monet_runtime
sudo cmake --install build --component monet_live
sudo install -Dm644 build/m3e/libprism_m3e.a /usr/lib/prism-monet/m3e/libprism_m3e.a
sudo install -Dm644 build/rmcc/libprism_rmcc.a /usr/lib/prism-monet/rmcc/libprism_rmcc.a
sudo install -Dm755 build/seed/prism-seed-5.x /usr/lib/prism-monet/seed/prism-seed-5.x
sudo install -Dm755 build/translator/prism-monet-translator /usr/lib/prism-monet/translator/prism-monet-translator
sudo python3 -B work/dev/live/ricetta-build.py /usr/lib/prism-monet /usr/lib/prism-monet
systemctl --user daemon-reload
systemctl --user enable --now prism-monet.service
```

---

## Usage

1. Open **System Settings → Colors & Themes → Colors** and select **`PRISM Monet Light`** or **`PRISM Monet Dark`**.
2. Every time you change your static wallpaper, Plasma updates the color scheme automatically.

### Useful CLI Commands

```bash
# Service status and live journal
systemctl --user status prism-monet.service
journalctl --user -u prism-monet.service -f

# Manual low-priority gallery prewarm
prism-monet --prewarm
prism-monet --prewarm --dry-run

# Clean restore of PRISM-managed schemes (stop the service first)
systemctl --user stop prism-monet.service
prism-monet --restore
```

### Environment Variables

| Variable | Default | Description |
| :--- | :--- | :--- |
| `PRISM_MONET_POLL_MS` | `30000` | Safety polling interval (ms) while idle (`1000..300000`) |
| `PRISM_MONET_PREWARM_ENABLED` | `1` | Set to `0` to disable automatic background prewarm |
| `PRISM_MONET_PREWARM_GALLERY_DIR` | Standard KDE wallpaper gallery | Custom directory for gallery prewarm |

---

## Isolated Verification & Tests

All tests run completely isolated (private `HOME`/`XDG_*`, `QT_QPA_PLATFORM=offscreen`) without touching the user's KDE session.

### 1. C++20 Engine, Golden Parity & RMCC v2 (`4` CTests)
```bash
cmake -S work -B /tmp/prism-unit -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
  -DPRISM_BUILD_CLASSIC=OFF -DPRISM_BUILD_M3E=ON -DPRISM_BUILD_RMCC=OFF \
  -DPRISM_BUILD_KDE=OFF -DPRISM_BUILD_SEED=OFF -DPRISM_BUILD_TRANSLATOR=OFF -DPRISM_BUILD_LIVE=OFF
cmake --build /tmp/prism-unit
ctest --test-dir /tmp/prism-unit --output-on-failure
```

### 2. Live Controller, Prewarm & Resilience Suite (`Q02–Q06`)
```bash
PRISM_LIVE_TEST_SCRATCH=/tmp/prism-test python3 -B work/dev/live/tests/prepara_lab.py
PRISM_LIVE_TEST_SCRATCH=/tmp/prism-test \
  PRISM_LIVE_FROZEN_RUNTIME=/usr/lib/prism-monet \
  python3 -B work/dev/live/tests/test_cumulative_fase3.py
```

---

## Licenses

**PRISM Monet** is released under **`GPL-3.0-or-later`** (see [`LICENSE`](LICENSE)) and is fully compatible with its third-party components:

- **PRISM Monet code (C++20, `libprism_rmcc`, orchestration, live controller, systemd unit, runtime scripts, tests, packaging) & KDE Plasma integration**: **`GPL-3.0-or-later`** (includes adaptations from KDE Plasma `PackageFinder`, `GPL-2.0-or-later`).
- **Material Color Utilities algorithms (`libprism_m3e`: `Wu`/`WSMeans`/`Celebi`/`Score`, `HCT`/`CAM16`, `Blend.harmonize`, Material 3 Expressive / CMF 2026)** (Google LLC and contributors): **`Apache-2.0`** (see [`work/dev/material/LICENSE`](work/dev/material/LICENSE) and [`THIRD-PARTY-NOTICES.md`](THIRD-PARTY-NOTICES.md)).
