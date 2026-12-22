# PRISM Monet for KDE Plasma 6

**English** | **[Italiano](README.it.md)** | **[Español](README.es.md)**

**PRISM Monet** generates and applies Material 3 Expressive / Monet color schemes (**PRISM Monet Light** and **PRISM Monet Dark**) derived from the active static wallpaper on **KDE Plasma 6 (Wayland)**, preserving semantic coherence, geometric rigor, and user sovereignty.

---

## Philosophy: Translating Between Two Chromatic Grammars

Android Material and KDE Plasma 6 do not merely use different palettes; they speak two distinct **formal chromatic grammars**:

- **Material 3 Expressive** models mobile and ChromeOS interfaces through elevation planes (`surface_container_lowest` → `highest`), inverse surfaces (`inverse_surface`, `inverse_on_surface`, `inverse_primary`), and component intent (`primary`, `secondary_container`, `tertiary`, `error`).
- **KDE Plasma 6 (`KColorScheme` / KWin / Kirigami)** models a multi-window desktop through seven semantic container groups (`Window`, `View`, `Button`, `Selection`, `Tooltip`, `Complementary`, `Header` × Active/Inactive) plus `WM` — **172 concrete color slots**.

Copying raw RGB values from one system to the other breaks meaning. **PRISM Monet** performs a **semantic translation in pure C++20** (zero Java/Kotlin runtime dependencies): each color role is translated so that visual hierarchy, active/inactive window distinction, state legibility, and functional signals retain the same *sense* inside KDE Plasma.

---

## Chromatic Geometry & Single-Seed Vector Model (`5.3.10`)

The color engine operates in **HCT** (*Hue, Chroma, Tone*), a perceptual cylindrical coordinate space $(H, C, T)$ that admits an equivalent Cartesian vector representation in $\mathbb{R}^3$:

$$\vec{v} = (C\cos H,\; C\sin H,\; T) \in \mathbb{R}^3$$

This representation cleanly decouples **chromatic identity** (the 2D horizontal plane $(H, C)$) from **luminance and contrast** (the orthogonal vertical axis $T \in [0, 100]$).

### Zero Hardcoded Colors, Zero Arbitrary Angles
Starting from a **single seed** $S_1$ extracted from the wallpaper, `libprism_m3e` computes the five core Material families and the native red error vector $\vec{p}_R = (H_{\text{err}}, C_{\text{err}})$ (with $H_{\text{err}} \in [12^\circ, 32^\circ]$). Exploiting rotational invariance on the chromatic plane $(H, C)$, the remaining functional families (`positive` / green and `warning` / amber-yellow) are uniquely determined by two elementary linear-algebra operations:

1. **Triadic symmetry ($C_3$ rotation by $+120^\circ$)**:
   $$\vec{p}_G = R(+120^\circ)\,\vec{p}_R = (H_{\text{err}} + 120^\circ,\; C_{\text{err}}) \qquad (\text{positive / green})$$
2. **Exact vector sum (additive red + green = yellow)**:
   $$\vec{p}_Y = \vec{p}_R + \vec{p}_G = (H_{\text{err}} + 60^\circ,\; C_{\text{err}}) \qquad (\text{warning / amber-yellow})$$
   Because $\|\vec{p}_R\| = \|\vec{p}_G\| = C_{\text{err}}$ and the angle between them is $120^\circ$, $\|\vec{p}_R + \vec{p}_G\| = \sqrt{2C^2 + 2C^2\cos 120^\circ} = C_{\text{err}}$ exactly — no normalization factor and no arbitrary constants are required.

### Orthogonal Lifting Along $T$ (`RMCC v2`)
On the 2D chromatic plane, the three vectors $(\vec{p}_R, \vec{p}_Y, \vec{p}_G)$ are linearly dependent (any pair spans $\mathbb{R}^2$, and $\vec{p}_R$ alone generates the entire triad). The tonal resolver and **`libprism_rmcc` (RMCC v2)** then lift each vector orthogonally along the vertical tone axis $T \in [0, 100]$ relative to each KDE surface plane (Light or Dark):
- In $\mathbb{R}^3$, the lifted triad is **linearly independent** ($\det(\vec{v}_R, \vec{v}_Y, \vec{v}_G) \neq 0$), ensuring three perceptually distinct functional signals.
- `RMCC v2` searches exclusively along each role's continuous `TonalPalette(H, C)` (`T0..T100`), guaranteeing **WCAG 2.2 AA (`≥ 4.5:1`) / AAA (`≥ 7.0:1`)** without ever distorting $H$ or $C$.

---

## Architecture & Semantic Mapping (`5.3.10`)

```text
Wallpaper (Wayland / KPackage)
   └─▶ PRISM Seed P06 (Wu → WSMeans 64-bit → Celebi → Score, C++20)
         └─▶ Material 3 Expressive / CMF 2026 Engine (libprism_m3e, C++20)
               ├─ 5 modern Google schemes (Expressive [default], TonalSpot, Neutral, Vibrant, CMF 1/2-seed)
               └─ Single-seed triadic functional palettes (0 hardcoded colors: p_G = R(+120°)·p_R, p_Y = p_R + p_G)
                     └─▶ KDE 5.3.10 Semantic Translator + RMCC v2 (libprism_rmcc, T0..T100 WCAG 2.2)
                           └─▶ Atomic SHA-256 Catalog + Live Controller (D-Bus, Prewarm, User Sovereignty)
```

| KDE Context | Active | Inactive | Semantic Role in KDE Plasma 6 |
| :--- | :--- | :--- | :--- |
| **`Colors:Window`** | `surface` / `on_surface` | `surface` / `on_surface_variant` | Base window surface |
| **`Colors:View`** | `surface_container_lowest` / `on_surface` | `surface_container_lowest` / `on_surface_variant` | Content views & lists (`BackgroundAlternate = surface_container_low`) |
| **`Colors:Header` & `WM`** | `surface_container_high` / `on_surface` | `surface` / `on_surface_variant` | Clear surface separation between active and inactive windows |
| **`Colors:Button`** | `surface_container_high` / `on_surface` | `surface_container` / `on_surface_variant` | Neutral elevated controls, zero collision with `Selection[Inactive]` |
| **`Colors:Selection`** | `primary` (`alt: primary_dim`) / full 10-role palette | `primary_container` / full 10-role palette | Full semantic/functional palette on Selection, lifted to `≥ 4.5:1` AA by `RMCC v2` |
| **`Colors:Tooltip`** | `inverse_surface` / `opposite.on_surface` | `inverse_surface` / `opposite.on_surface_variant` | Native Material inverse tooltip (`ForegroundLink = inverse_primary`, `Normal > Inactive`) |
| **`Colors:Complementary`** | Light: `inverse_surface` · Dark: `surface_container_highest` | Light: `inverse_surface` · Dark: `surface_container_highest` | Contrasting dark panels in Light mode; elevated dark (never white) in Dark mode |
| **Functional states** | `positive` (green), `warning` (amber), `error` (red) | Same single-seed triad | Pure vector derivation from `error`, guaranteed `≥ 4.5:1` AA by `RMCC v2` |

---

## Key Features

- **100% C++20 Deterministic Core**: bit-exact parity with Google Material Color Utilities (`576/576` combinations = `33,984/33,984` roles verified against upstream Kotlin) + `RMCC v2` verified across `60/60` KDE schemes (`8,520` slots, `0` AA violations, `0 UNSAT`).
- **Atomic Digest Catalog & Persistent C++20 Prewarm**: caches Light/Dark pairs by wallpaper SHA-256 and `recipe_id` (`static-<sha256>`). Uses an in-process zero-copy runtime and a persistent headless C++20 worker (`--batch-jsonl`, no `Qt6::Widgets`, ~58 ms/wallpaper) at low priority (`nice 19`, `ionice -c 3`) including custom slideshow `SlidePaths`, with immediate preemption (`INTERACTIVE > PREWARM`).
- **Low-Overhead Reactivity**: D-Bus hook on `org.kde.plasmashell` (`wallpaperChanged`), 1 Hz async in-process D-Bus slide probe for `org.kde.slideshow` (~0% idle CPU), `KNightTime` subscription (`org.kde.NightTime.Manager`) + exact transition timer for `#day-night`, `QFileSystemWatcher` on `~/.config/kdeglobals` (~350 ms) and `~/.cache/plasma_engine_potd/`, plus adaptive safety polling (`30 s` idle, `5 s` in transition; `PRISM_MONET_POLL_MS`).
- **User Sovereignty & Resilience**:
  - Foreign schemes (e.g. Breeze) are never overwritten; PRISM updates only its own `PrismMonetLight` / `PrismMonetDark` slots.
  - Manual user edits (`MANUAL_CHANGE_PRESERVED`) remain protected indefinitely with no TTL (see [CONTRATTO-STATO.md](work/dev/live/CONTRATTO-STATO.md)).
  - Atomic writes with `fsync`, automatic forensic quarantine (`.quarantine/`), crash reconciliation on startup, and clean `--restore`.
- **Automatic Startup**: systemd user unit `prism-monet.service` enabled on `graphical-session.target`.

> **Current scope**: static and deterministic KDE Plasma 6 wallpaper plugins — **Image** (`org.kde.image`, PNG/JPEG/static WebP, static KPackages and `#day-night` automatic solar & manual `KNightTime` schedules), **Slideshow** (`org.kde.slideshow`, 1 Hz D-Bus tracking + `SlidePaths` prewarm), **Plain Color** (`org.kde.color`, exact single-seed), **Tiled** (`org.kde.tiled`), **Picture of the Day** (`org.kde.potd`, local cache watcher), and **Haenau** (`org.kde.haenau`, SVGZ). Continuous animated wallpapers (`Hunyango`, videos) and interactive variant/contrast selection are planned for upcoming releases.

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
`prism-monet-live` enables `prism-monet.service` globally for future graphical logins (`systemctl --global enable prism-monet.service`).

#### Build locally from source
```bash
./packaging/prism-monet/build.sh /tmp/prism-build /tmp/prism-out
sudo pacman -U /tmp/prism-out/prism-monet-runtime-*.pkg.tar.zst /tmp/prism-out/prism-monet-live-*.pkg.tar.zst
systemctl --user daemon-reload
systemctl --user start prism-monet.service
```
> **Redistributable binary packages**: build on a standard Arch toolchain (`archlinux:base-devel` or `extra-x86_64-build` — see [`.github/workflows/build-arch.yml`](.github/workflows/build-arch.yml)) to guarantee universal `x86-64-baseline` ELF binaries. CachyOS `x86_64_v3`/`v4` hosts embed `x86-64-v3` requirements via system CRT objects.

### 2. Other Linux Distributions (Generic CMake, KDE Plasma 6)

Build dependencies: `cmake >= 3.28`, `ninja`, `g++` (C++20), `extra-cmake-modules`, `vulkan-headers`, `qt6-base`, `qt6-declarative`, `qt6-svg`, `kconfig`, `libkscreen`, `kpackage`, `kcoreaddons`, `libplasma`, `knighttime`, `python3`, `util-linux` (`ionice`).

```bash
cmake -S work -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/usr \
  -DPRISM_MONET_RELEASE=5.4.5 \
  -DBUILD_TESTING=OFF \
  -DPRISM_BUILD_DESKTOP=ON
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

## Usage & CLI

1. Open **System Settings → Colors & Themes → Colors** and select **`PRISM Monet Light`** or **`PRISM Monet Dark`**.
2. Every static wallpaper change automatically updates the active Plasma scheme.

```bash
# Service status and live logs
systemctl --user status prism-monet.service
journalctl --user -u prism-monet.service -f

# Manual low-priority gallery prewarm
prism-monet --prewarm
prism-monet --prewarm --dry-run

# Clean restore of PRISM-managed schemes (stop the service first)
systemctl --user stop prism-monet.service
prism-monet --restore
```

| Environment Variable | Default | Description |
| :--- | :--- | :--- |
| `PRISM_MONET_POLL_MS` | `30000` | Safety polling interval (ms) while idle (`1000..300000`) |
| `PRISM_MONET_PREWARM_ENABLED` | `1` | Set to `0` to disable automatic background prewarm |
| `PRISM_MONET_PREWARM_GALLERY_DIR` | Standard KDE wallpaper gallery | Custom directory for gallery prewarm |

---

## Isolated Verification & Tests

All tests run in private temporary environments (`HOME`/`XDG_*` isolated, `QT_QPA_PLATFORM=offscreen`) without modifying the user's KDE session.

### 1. C++20 Engine, Vector Identities, Google Golden & RMCC v2 (`4` CTests)
```bash
cmake -S work -B /tmp/prism-unit -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DPRISM_BUILD_DESKTOP=OFF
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

## Licensing & Legal Compatibility

**PRISM Monet** is licensed under **`GPL-3.0-or-later`** (see [`LICENSE`](LICENSE)). Every included or adapted component uses a license legally compatible with `GPL-3.0-or-later`, and all required upstream notices are shipped inside the binary packages (`/usr/share/licenses/prism-monet-runtime/`):

- **PRISM Monet original C++20 code** (single-seed triadic model, KDE `5.3.10` semantic translator, `libprism_rmcc`, live controller, systemd unit, runtime scripts, test suite, packaging): **`GPL-3.0-or-later`**.
- **KDE Plasma `PackageFinder` adaptations** (Paolo Capriotti, Fushan Wen): **`GPL-2.0-or-later`** (combined under `GPL-3.0-or-later`; original text in [`licenses/GPL-2.0-or-later.txt`](licenses/GPL-2.0-or-later.txt)).
- **Google Material Color Utilities algorithms** (`Wu`/`WSMeans`/`Celebi`/`Score`, `HCT`/`CAM16`, `Blend.harmonize`, Material 3 Expressive / CMF 2026): **`Apache-2.0`** (compatible with GPLv3+; full text and notice in [`licenses/APACHE-2.0.txt`](licenses/APACHE-2.0.txt) and [`licenses/MATERIAL-NOTICE.txt`](licenses/MATERIAL-NOTICE.txt)).
- **OKLab perceptual distance formulas** (Björn Ottosson): **`MIT` / Public Domain**.

Full details and attributions are documented in [`THIRD-PARTY-NOTICES.md`](THIRD-PARTY-NOTICES.md).
