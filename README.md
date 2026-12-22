# PRISM Monet for KDE Plasma 6 (`v5.4.5`)

**English** | **[Italiano](README.it.md)** | **[Español](README.es.md)**

**PRISM Monet** is a pure **C++20** deterministic chromatic engine and desktop service for **KDE Plasma 6 (Wayland)** that derives and applies Material 3 Expressive / Monet color schemes (**PRISM Monet Light** and **PRISM Monet Dark**) from the active wallpaper across all deterministic Plasma 6 wallpaper plugins — uniting formal semantic translation, perceptual geometry, pure-CPU efficiency, and strict user sovereignty.

---

## Philosophy: Translating Between Two Chromatic Grammars

Android Material and KDE Plasma 6 do not merely use different palettes; they embody two distinct **formal chromatic grammars**:

- **Material 3 Expressive** models mobile and ChromeOS interfaces through elevation planes (`surface_container_lowest` → `highest`), inverse surfaces (`inverse_surface`, `inverse_primary`), and component intent (`primary`, `secondary_container`, `tertiary`, `error`).
- **KDE Plasma 6 (`KColorScheme` / KWin / Kirigami)** models a multi-window desktop through seven semantic container groups (`Window`, `View`, `Button`, `Selection`, `Tooltip`, `Complementary`, `Header` × Active/Inactive) plus `WM` — **172 concrete color slots**.

Copying raw RGB values across grammars destroys meaning. **PRISM Monet** separates the problem into two formal levels:
1. **Surface semantics (Pass 1):** each KDE container plane defines a distinct spatial and functional context (normal surfaces, inverse surfaces, colored selection).
2. **Foreground & status fidelity (Pass 2):** every text, decoration, and functional role preserves its 2D chromatic identity $(H, C)$ while adapting orthogonally along the luminance axis $T$ to guarantee legibility and strict hierarchy (`ForegroundNormal > ForegroundInactive`) on the surface beneath it.

All computation executes in **pure C++20** (zero Java/Kotlin runtime dependencies, zero GPU wake-up).

---

## Chromatic Geometry & Single-Seed Vector Model

The engine operates in the perceptual cylindrical space **HCT** (*Hue, Chroma, Tone*), $(H, C, T)$, which admits an equivalent Cartesian vector representation in $\mathbb{R}^3$:

$$\vec{v} = (C\cos H,\; C\sin H,\; T) \in \mathbb{R}^3$$

This decomposition decouples **chromatic identity** (the 2D horizontal chromatic plane $(H, C)$) from **luminance and WCAG contrast** (the orthogonal vertical axis $T \in [0, 100]$).

### Zero Hardcoded Colors, Zero Arbitrary Angles
Starting from a **single seed** $S_1$ (either extracted from an image via `Wu → WSMeans 64-bit → Celebi → Score`, or taken verbatim in `org.kde.color`), `libprism_m3e` computes the five core Material families and the native red error vector $\vec{p}_R = (H_{\text{err}}, C_{\text{err}})$ (with $H_{\text{err}} \in [12^\circ, 32^\circ]$). Exploiting rotational invariance on the chromatic plane $(H, C)$, the remaining functional families (`positive` / green and `warning` / amber-yellow) are uniquely determined by two elementary linear-algebra operations:

1. **Triadic symmetry ($C_3$ rotation by $+120^\circ$)**:
   $$\vec{p}_G = R(+120^\circ)\,\vec{p}_R = (H_{\text{err}} + 120^\circ,\; C_{\text{err}}) \qquad (\text{positive / green})$$
2. **Exact vector sum (additive red + green = yellow)**:
   $$\vec{p}_Y = \vec{p}_R + \vec{p}_G = (H_{\text{err}} + 60^\circ,\; C_{\text{err}}) \qquad (\text{warning / amber-yellow})$$
   Because $\|\vec{p}_R\| = \|\vec{p}_G\| = C_{\text{err}}$ and the angle between them is exactly $120^\circ$, we obtain $\|\vec{p}_R + \vec{p}_G\| = \sqrt{2C^2 + 2C^2\cos 120^\circ} = C_{\text{err}}$ with zero normalization factors and zero arbitrary constants.

### Orthogonal Lifting Along $T$ (`RMCC v2`)
On the 2D chromatic plane, the three vectors $(\vec{p}_R, \vec{p}_Y, \vec{p}_G)$ are linearly dependent ($\vec{p}_R$ alone generates the entire triad). **`libprism_rmcc` (RMCC v2)** then lifts each role orthogonally along its continuous `TonalPalette(H, C)` (`T0..T100`) relative to each KDE surface plane (Light or Dark):
- In $\mathbb{R}^3$, the lifted triad is **linearly independent** ($\det(\vec{v}_R, \vec{v}_Y, \vec{v}_G) \neq 0$), ensuring three perceptually distinct functional signals.
- `RMCC v2` is strictly conservative: already-conforming slots remain untouched; non-conforming slots search the minimal tonal displacement $\Delta T$ guaranteeing **WCAG 2.2 AA (`≥ 4.5:1` text, `≥ 3.0:1` decorations)** or **AAA (`≥ 7.0:1`)** without ever distorting $H$ or $C$.
- Every Active KDE group satisfies the strict visual hierarchy invariant $\mathrm{CR}(\text{ForegroundNormal}, \text{bg}) \ge \mathrm{CR}(\text{ForegroundInactive}, \text{bg})$.

---

## Architecture & Semantic Mapping (`5.4.5`)

```text
KDE Plasma 6 Wallpaper Source (D-Bus / KNightTime / PotD Cache / SVGZ / Solid Color)
   └─▶ Fused Headless C++20 Worker (prism-monet-translator --image / --batch-jsonl, Qt6::Gui only)
         ├─ Seed Extraction P06 (Wu → WSMeans 64-bit → Celebi → Score, 12,544 px) or exact PRISM-COLOR seed
         ├─ Material 3 Expressive / CMF 2026 Engine (libprism_m3e, C++20)
         │     ├─ 5 modern Google schemes (Expressive [default], TonalSpot, Neutral, Vibrant, CMF 1/2-seed)
         │     └─ Single-seed triadic functional palettes (0 hardcoded colors: p_G = R(+120°)·p_R, p_Y = p_R + p_G)
         └─ KDE Semantic Translator (grammar 5.3.10, 172 slots) + RMCC v2 (libprism_rmcc, T0..T100 WCAG 2.2)
               └─▶ In-Process Zero-Copy Atomic SHA-256 Catalog + Live Controller (D-Bus, Prewarm, User Sovereignty)
```

### KDE Semantic Mapping (172 Concrete Slots, Grammar `5.3.10`)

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

## KDE Plasma 6 Wallpaper Plugin Coverage (`5.4.5`)

| Plasma 6 Plugin | Plugin ID | Status | Deterministic Mechanism |
| :--- | :--- | :---: | :--- |
| **Image** | `org.kde.image` | **Supported** | PNG, JPEG, static WebP, static KPackages (`#light`, `#dark`, Plasma palette), and **`#day-night`** via **`KNightTime`** (`KDarkLightScheduleProvider` supporting both automatic solar `Location` and manual `Times` schedules + `DarkLightScheduleState` fallback + exact midpoint transition timer). |
| **Slideshow** | `org.kde.slideshow` | **Supported** | 1 Hz async in-process D-Bus slide probe (`org.kde.PlasmaShell.wallpaper(screen)`, ~0% idle CPU, ~1 s reaction on auto-slide or *"Next Wallpaper Image"*) + automatic `SlidePaths` low-priority prewarm. |
| **Plain Color** | `org.kde.color` | **Supported** | Immutable 23-byte exact-seed descriptor (`PRISM-COLOR:0xFFRRGGBB\n`): bypasses Wu quantization and chroma filtering so any solid color — including neutral grays, black, and white — maps directly to $S_1$ with zero blue fallback. |
| **Tiled** | `org.kde.tiled` | **Supported** | Static local tile images (PNG, JPEG, static WebP). |
| **Picture of the Day** | `org.kde.potd` | **Supported** | Read-only resolution of Plasma's local `plasma_engine_potd` cache (`apod`, resolution-matched `bing:<WxH>`, dated `provider:YYYY-MM-DD`) + live `QFileSystemWatcher`. |
| **Haenau** | `org.kde.haenau` | **Supported** | Native SVGZ decoding of Plasma's fixed-palette `wallpaper.svgz` (`0xFF0224F3`). |
| **Hunyango** & continuous animations | `org.kde.hunyango`, animated WebP/GIF | **Deliberately out of scope** | Non-deterministic continuous hue randomization (`Math.random()` in QML RAM, not exposed over D-Bus) and frame-animated assets are intentionally excluded to preserve visual stability and deterministic state authority. |

---

## Key Features & Engineering Guarantees

- **100% C++20 Deterministic Core**: bit-exact parity with Google Material Color Utilities (`576/576` combinations = `33,984/33,984` roles verified against upstream Kotlin) + `RMCC v2` verified across `60/60` KDE schemes (`8,520` slots, `420/420` Active groups satisfy `Normal >= Inactive`, `0` AA violations, `0 UNSAT`).
- **Pure-CPU Persistent Worker & Zero-Copy Runtime**: in-process `prewarm.py` / `tentativo.py` / `produttore.py` orchestration, cached `build_sha256` stat signatures, streaming 1 MiB SHA-256 hashing, zero wallpaper disk copies, and a persistent headless C++20 worker (`prism-monet-translator --batch-jsonl`, `Qt6::Gui` only, ~58 ms/wallpaper) at `nice 19` + `ionice -c 3` with immediate preemption (`INTERACTIVE > PREWARM`).
- **Low-Overhead Reactivity**: D-Bus signals (`wallpaperChanged`, `org.kde.NightTime.Manager::Refreshed`), 1 Hz async D-Bus slideshow probe, `QFileSystemWatcher` on `~/.config/kdeglobals` (~350 ms) and `~/.cache/plasma_engine_potd/`, exact one-shot `#day-night` transition timer, plus adaptive safety polling (`30 s` idle, `5 s` in transition; `PRISM_MONET_POLL_MS`).
- **User Sovereignty & Crash Resilience**:
  - Foreign schemes (e.g. Breeze) are never overwritten; PRISM updates only its own `PrismMonetLight` / `PrismMonetDark` slots.
  - Manual user edits (`MANUAL_CHANGE_PRESERVED`) remain protected indefinitely with no TTL (see [CONTRATTO-STATO.md](work/dev/live/CONTRATTO-STATO.md)).
  - Atomic `fsync` + `rename` writes, automatic forensic quarantine (`.quarantine/`), startup reconciliation after crashes, and clean `--restore`.
- **Automatic Startup**: systemd user unit `prism-monet.service` enabled on `graphical-session.target`.

---

## Installation

### 1. Arch Linux / CachyOS / EndeavourOS (`.pkg.tar.zst`)

#### From prebuilt universal `x86-64-baseline` packages (GitHub Releases)
```bash
sha256sum -c SHA256SUMS
sudo pacman -U \
  prism-monet-runtime-5.4.5-1-x86_64.pkg.tar.zst \
  prism-monet-live-5.4.5-1-x86_64.pkg.tar.zst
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
2. Every wallpaper change across any supported Plasma 6 plugin updates the active color scheme automatically.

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

All tests execute in private temporary environments (`HOME`/`XDG_*` isolated, `QT_QPA_PLATFORM=offscreen`) without touching the user's live KDE session.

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

- **PRISM Monet original C++20 code** (single-seed triadic model, KDE semantic translator, `libprism_rmcc`, fused headless worker, live controller, systemd unit, runtime scripts, test suite, packaging): **`GPL-3.0-or-later`**.
- **KDE Plasma `PackageFinder` adaptations** (Paolo Capriotti, Fushan Wen): **`GPL-2.0-or-later`** (combined under `GPL-3.0-or-later`; original text in [`licenses/GPL-2.0-or-later.txt`](licenses/GPL-2.0-or-later.txt)).
- **Google Material Color Utilities algorithms** (`Wu`/`WSMeans`/`Celebi`/`Score`, `HCT`/`CAM16`, `Blend.harmonize`, Material 3 Expressive / CMF 2026): **`Apache-2.0`** (compatible with GPLv3+; full text and notice in [`licenses/APACHE-2.0.txt`](licenses/APACHE-2.0.txt) and [`licenses/MATERIAL-NOTICE.txt`](licenses/MATERIAL-NOTICE.txt)).
- **OKLab perceptual distance formulas** (Björn Ottosson): **`MIT` / Public Domain**.

Full details and attributions are documented in [`THIRD-PARTY-NOTICES.md`](THIRD-PARTY-NOTICES.md).
