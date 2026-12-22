# PRISM Monet for KDE Plasma 6

**[English](README.md)** | **[Italiano](README.it.md)** | **Español**

**PRISM Monet** genera y aplica automáticamente esquemas de color Material 3 Expressive / Monet (**PRISM Monet Light** y **PRISM Monet Dark**) derivados del fondo de pantalla estático activo en **KDE Plasma 6 (Wayland)**, combinando coherencia semántica, rigor geométrico y plena soberanía del usuario.

---

## Filosofía: traducir entre dos gramáticas cromáticas

Android Material y KDE Plasma 6 no difieren únicamente en sus paletas: hablan dos **gramáticas cromáticas formales** distintas:

- **Material 3 Expressive** modela interfaces móviles y ChromeOS mediante planos de elevación (`surface_container_lowest` → `highest`), superficies inversas (`inverse_surface`, `inverse_on_surface`, `inverse_primary`) e intención del componente (`primary`, `secondary_container`, `tertiary`, `error`).
- **KDE Plasma 6 (`KColorScheme` / KWin / Kirigami)** modela un escritorio multiventana mediante siete grupos contenedores semánticos (`Window`, `View`, `Button`, `Selection`, `Tooltip`, `Complementary`, `Header` × Active/Inactive) más `WM` — **172 ranuras de color concretas**.

Copiar valores RGB sin traducir destruye el significado. **PRISM Monet** ejecuta una **traducción semántica en C++20 puro** (sin dependencias Java/Kotlin en tiempo de ejecución): cada rol cromático se traduce de modo que la jerarquía visual, la diferenciación entre ventana activa e inactiva, la legibilidad de estados y las señales funcionales conserven el mismo *sentido* dentro de KDE Plasma.

---

## Geometría del espacio cromático y modelo vectorial de semilla única (`5.3.10`)

El motor opera en el espacio perceptual cilíndrico **HCT** (*Hue, Chroma, Tone*), $(H, C, T)$, que admite una representación vectorial cartesiana equivalente en $\mathbb{R}^3$:

$$\vec{v} = (C\cos H,\; C\sin H,\; T) \in \mathbb{R}^3$$

Esta descomposición separa ortogonalmente la **identidad cromática** (el plano horizontal 2D $(H, C)$) de la **luminancia y el contraste** (el eje vertical $T \in [0, 100]$).

### Cero colores arbitrarios, cero ángulos arbitrarios
A partir de una **única semilla** $S_1$ extraída del fondo de pantalla, `libprism_m3e` determina las cinco familias principales de Material y el vector nativo de error $\vec{p}_R = (H_{\text{err}}, C_{\text{err}})$ (con $H_{\text{err}} \in [12^\circ, 32^\circ]$). Aprovechando la invariancia rotacional en el plano cromático $(H, C)$, las otras dos familias funcionales (`positive` / verde y `warning` / ámbar-amarillo) quedan **unívocamente determinadas** mediante dos operaciones elementales de álgebra lineal:

1. **Simetría triádica (rotación $C_3$ de $+120^\circ$)**:
   $$\vec{p}_G = R(+120^\circ)\,\vec{p}_R = (H_{\text{err}} + 120^\circ,\; C_{\text{err}}) \qquad (\text{positive / verde})$$
2. **Suma vectorial exacta (ley aditiva rojo + verde = amarillo)**:
   $$\vec{p}_Y = \vec{p}_R + \vec{p}_G = (H_{\text{err}} + 60^\circ,\; C_{\text{err}}) \qquad (\text{warning / ámbar-amarillo})$$
   Dado que $\|\vec{p}_R\| = \|\vec{p}_G\| = C_{\text{err}}$ y el ángulo entre ambos es exactamente $120^\circ$, se cumple $\|\vec{p}_R + \vec{p}_G\| = \sqrt{2C^2 + 2C^2\cos 120^\circ} = C_{\text{err}}$: no se requiere ningún factor de normalización ni constante arbitraria.

### Elevación ortogonal a lo largo de $T$ (`RMCC v2`)
En el plano cromático 2D los tres vectores $(\vec{p}_R, \vec{p}_Y, \vec{p}_G)$ son linealmente dependientes (cualquier par genera $\mathbb{R}^2$, y solo $\vec{p}_R$ genera toda la tríada). El resolutor tonal y **`libprism_rmcc` (RMCC v2)** elevan entonces cada vector ortogonalmente a lo largo del eje vertical $T \in [0, 100]$ respecto al plano de cada superficie KDE (Light o Dark):
- En $\mathbb{R}^3$, la tríada elevada es **linealmente independiente** ($\det(\vec{v}_R, \vec{v}_Y, \vec{v}_G) \neq 0$), garantizando tres señales funcionales perceptualmente diferenciadas.
- `RMCC v2` busca exclusivamente a lo largo de la `TonalPalette(H, C)` continua (`T0..T100`) de cada rol, garantizando **WCAG 2.2 AA (`≥ 4.5:1`) / AAA (`≥ 7.0:1`)** sin deformar jamás $H$ ni $C$.

---

## Arquitectura y mapeo semántico (`5.3.10`)

```text
Wallpaper (Wayland / KPackage)
   └─▶ PRISM Seed P06 (Wu → WSMeans 64-bit → Celebi → Score, C++20)
         └─▶ Motor Material 3 Expressive / CMF 2026 (libprism_m3e, C++20)
               ├─ 5 variantes modernas de Google (Expressive [predeterminado], TonalSpot, Neutral, Vibrant, CMF 1/2 semillas)
               └─ Paletas funcionales triádicas de semilla única (0 colores fijos: p_G = R(+120°)·p_R, p_Y = p_R + p_G)
                     └─▶ Traductor Semántico KDE 5.3.10 + RMCC v2 (libprism_rmcc, T0..T100 WCAG 2.2)
                           └─▶ Catálogo atómico SHA-256 + Live Controller (D-Bus, Prewarm, Soberanía del usuario)
```

| Contexto KDE | Active | Inactive | Rol Semántico en KDE Plasma 6 |
| :--- | :--- | :--- | :--- |
| **`Colors:Window`** | `surface` / `on_surface` | `surface` / `on_surface_variant` | Superficie base de ventana |
| **`Colors:View`** | `surface_container_lowest` / `on_surface` | `surface_container_lowest` / `on_surface_variant` | Vistas de contenido y listas (`BackgroundAlternate = surface_container_low`) |
| **`Colors:Header` y `WM`** | `surface_container_high` / `on_surface` | `surface` / `on_surface_variant` | Separación clara de superficie entre ventana activa e inactiva |
| **`Colors:Button`** | `surface_container_high` / `on_surface` | `surface_container` / `on_surface_variant` | Controles neutros elevados, cero colisión con `Selection[Inactive]` |
| **`Colors:Selection`** | `primary` (`alt: primary_dim`) / paleta completa 10 roles | `primary_container` / paleta completa 10 roles | Paleta semántica y funcional completa en Selection, garantizada `≥ 4.5:1` AA por `RMCC v2` |
| **`Colors:Tooltip`** | `inverse_surface` / `opposite.on_surface` | `inverse_surface` / `opposite.on_surface_variant` | Tooltip inverso nativo de Material (`ForegroundLink = inverse_primary`, `Normal > Inactive`) |
| **`Colors:Complementary`** | Light: `inverse_surface` · Dark: `surface_container_highest` | Light: `inverse_surface` · Dark: `surface_container_highest` | Paneles oscuros de contraste en Light; oscuro elevado (nunca blanco) en Dark |
| **Estados funcionales** | `positive` (verde), `warning` (ámbar), `error` (rojo) | Misma tríada de semilla única | Derivación vectorial pura desde `error`, garantizada `≥ 4.5:1` AA por `RMCC v2` |

---

## Características principales

- **Núcleo determinista 100% C++20**: paridad bit-exact con Google Material Color Utilities (`576/576` combinaciones = `33.984/33.984` roles verificados frente al Kotlin upstream) + `RMCC v2` verificado en `60/60` esquemas KDE (`8.520` ranuras, `0` infracciones AA, `0 UNSAT`).
- **Catálogo atómico por digest y Prewarm C++20 persistente**: almacena pares Light/Dark por SHA-256 del fondo y `recipe_id` (`static-<sha256>`). Emplea un runtime en proceso sin copias y un worker C++20 persistente sin GUI (`--batch-jsonl`, sin `Qt6::Widgets`, ~58 ms/fondo) con baja prioridad (`nice 19`, `ionice -c 3`), incluyendo carpetas `SlidePaths` de Presentación, con preferencia inmediata (`INTERACTIVE > PREWARM`).
- **Reactividad con bajo consumo**: enganche D-Bus en `org.kde.plasmashell` (`wallpaperChanged`), sonda D-Bus asíncrona en proceso a 1 Hz para `org.kde.slideshow` (~0% CPU en reposo), suscripción `KNightTime` (`org.kde.NightTime.Manager`) + temporizador exacto para `#day-night`, `QFileSystemWatcher` sobre `~/.config/kdeglobals` (~350 ms) y `~/.cache/plasma_engine_potd/`, además de sondeo adaptativo de seguridad (`30 s` en reposo, `5 s` en transición; `PRISM_MONET_POLL_MS`).
- **Soberanía del usuario y resiliencia**:
  - Los esquemas ajenos (p. ej. Breeze) nunca se sobrescriben; PRISM actualiza únicamente sus propias ranuras `PrismMonetLight` / `PrismMonetDark`.
  - Las ediciones manuales (`MANUAL_CHANGE_PRESERVED`) permanecen protegidas indefinidamente sin TTL (ver [CONTRATTO-STATO.md](work/dev/live/CONTRATTO-STATO.md)).
  - Escrituras atómicas con `fsync`, cuarentena forense automática (`.quarantine/`), reconciliación tras fallos al iniciar y `--restore` limpio.
- **Inicio automático**: unidad de usuario systemd `prism-monet.service` habilitada en `graphical-session.target`.

> **Alcance actual**: complementos de fondo estáticos y deterministas de KDE Plasma 6 — **Imagen** (`org.kde.image`, PNG/JPEG/WebP estático, KPackages estáticos y `#day-night` con horario solar automático o manual mediante `KNightTime`), **Presentación** (`org.kde.slideshow`, seguimiento D-Bus a 1 Hz + prewarm de `SlidePaths`), **Color plano** (`org.kde.color`, semilla exacta), **Mosaico** (`org.kde.tiled`), **Imagen del día** (`org.kde.potd`, observador de caché local) y **Haenau** (`org.kde.haenau`, SVGZ). Los fondos animados continuos (`Hunyango`, vídeo) y la selección interactiva de variante/contraste están planificados para versiones posteriores.

---

## Instalación

### 1. Arch Linux / CachyOS / EndeavourOS (`.pkg.tar.zst`)

#### Desde paquetes precompilados universales `x86-64-baseline` (GitHub Actions / Releases)
```bash
sudo pacman -U \
  prism-monet-runtime-<ver>-x86_64.pkg.tar.zst \
  prism-monet-live-<ver>-x86_64.pkg.tar.zst
systemctl --user daemon-reload
systemctl --user start prism-monet.service
```
`prism-monet-live` habilita globalmente `prism-monet.service` para futuras sesiones gráficas (`systemctl --global enable prism-monet.service`).

#### Compilación local desde el código fuente
```bash
./packaging/prism-monet/build.sh /tmp/prism-build /tmp/prism-out
sudo pacman -U /tmp/prism-out/prism-monet-runtime-*.pkg.tar.zst /tmp/prism-out/prism-monet-live-*.pkg.tar.zst
systemctl --user daemon-reload
systemctl --user start prism-monet.service
```
> **Paquetes binarios redistribuibles**: compila en una toolchain Arch estándar (`archlinux:base-devel` o `extra-x86_64-build` — ver [`.github/workflows/build-arch.yml`](.github/workflows/build-arch.yml)) para garantizar binarios ELF universales `x86-64-baseline`. Los sistemas CachyOS `x86_64_v3`/`v4` imprimen requisitos `x86-64-v3` a través de los objetos CRT del sistema.

### 2. Otras distribuciones Linux (CMake genérico, KDE Plasma 6)

Dependencias de compilación: `cmake >= 3.28`, `ninja`, `g++` (C++20), `extra-cmake-modules`, `vulkan-headers`, `qt6-base`, `qt6-declarative`, `qt6-svg`, `kconfig`, `libkscreen`, `kpackage`, `kcoreaddons`, `libplasma`, `knighttime`, `python3`, `util-linux` (`ionice`).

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

## Uso y CLI

1. Abre **Preferencias del sistema → Colores y temas → Colores** y selecciona **`PRISM Monet Light`** o **`PRISM Monet Dark`**.
2. Cada cambio de fondo estático actualiza automáticamente el esquema activo de Plasma.

```bash
# Estado del servicio y registros en tiempo real
systemctl --user status prism-monet.service
journalctl --user -u prism-monet.service -f

# Precatalogación manual de la galería (baja prioridad)
prism-monet --prewarm
prism-monet --prewarm --dry-run

# Restauración limpia de los esquemas gestionados por PRISM (detén primero el servicio)
systemctl --user stop prism-monet.service
prism-monet --restore
```

| Variable de entorno | Valor predeterminado | Descripción |
| :--- | :--- | :--- |
| `PRISM_MONET_POLL_MS` | `30000` | Intervalo (ms) de sondeo de seguridad en reposo (`1000..300000`) |
| `PRISM_MONET_PREWARM_ENABLED` | `1` | Establece `0` para desactivar el prewarm automático en segundo plano |
| `PRISM_MONET_PREWARM_GALLERY_DIR` | Galería KDE estándar | Directorio personalizado para el prewarm |

---

## Verificación y pruebas en entorno aislado

Todas las pruebas se ejecutan en entornos temporales aislados (`HOME`/`XDG_*` privados, `QT_QPA_PLATFORM=offscreen`) sin modificar la sesión KDE del usuario.

### 1. Motor C++20, Identidades Vectoriales, Golden de Google y RMCC v2 (`4` CTests)
```bash
cmake -S work -B /tmp/prism-unit -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DPRISM_BUILD_DESKTOP=OFF
cmake --build /tmp/prism-unit
ctest --test-dir /tmp/prism-unit --output-on-failure
```

### 2. Controlador Live, Prewarm y Resiliencia (`Q02–Q06`)
```bash
PRISM_LIVE_TEST_SCRATCH=/tmp/prism-test python3 -B work/dev/live/tests/prepara_lab.py
PRISM_LIVE_TEST_SCRATCH=/tmp/prism-test \
  PRISM_LIVE_FROZEN_RUNTIME=/usr/lib/prism-monet \
  python3 -B work/dev/live/tests/test_cumulative_fase3.py
```

---

## Licencias y compatibilidad legal

**PRISM Monet** se distribuye bajo la licencia **`GPL-3.0-or-later`** (ver [`LICENSE`](LICENSE)). Cada componente incluido o adaptado emplea una licencia jurídicamente compatible con la redistribución bajo `GPL-3.0-or-later`, y todos los avisos exigidos se instalan también dentro de los paquetes binarios (`/usr/share/licenses/prism-monet-runtime/`):

- **Código original C++20 de PRISM Monet** (modelo triádico de semilla única, traductor semántico KDE `5.3.10`, `libprism_rmcc`, controlador live, unidad systemd, scripts de ejecución, suite de pruebas, empaquetado): **`GPL-3.0-or-later`**.
- **Adaptaciones de KDE Plasma `PackageFinder`** (Paolo Capriotti, Fushan Wen): **`GPL-2.0-or-later`** (combinadas bajo `GPL-3.0-or-later`; texto original en [`licenses/GPL-2.0-or-later.txt`](licenses/GPL-2.0-or-later.txt)).
- **Algoritmos de Google Material Color Utilities** (`Wu`/`WSMeans`/`Celebi`/`Score`, `HCT`/`CAM16`, `Blend.harmonize`, Material 3 Expressive / CMF 2026): **`Apache-2.0`** (totalmente compatible con GPLv3+; texto completo y aviso en [`licenses/APACHE-2.0.txt`](licenses/APACHE-2.0.txt) y [`licenses/MATERIAL-NOTICE.txt`](licenses/MATERIAL-NOTICE.txt)).
- **Fórmulas del espacio perceptual OKLab** (Björn Ottosson): **`MIT` / Dominio Público**.

Los detalles y atribuciones completas se encuentran en [`THIRD-PARTY-NOTICES.md`](THIRD-PARTY-NOTICES.md).
