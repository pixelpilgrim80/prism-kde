# PRISM Monet for KDE Plasma 6

**[English](README.md)** | **Italiano**

**PRISM Monet** genera e applica automaticamente schemi colore Material 3 Expressive / Monet (**PRISM Monet Light** e **PRISM Monet Dark**) coerenti con lo sfondo statico attivo su **KDE Plasma 6 (Wayland)**, rispettando rigorosamente le scelte manuali dell'utente.

## Filosofia e Architettura

Android Material e KDE Plasma parlano due "lingue cromatiche" diverse: Material modella superfici e intenzioni dei componenti per mobile/ChromeOS (`primary`, `surface_container_high`, `inverse_surface`, `on_surface_variant`, ecc.), mentre KDE Plasma modella il desktop tramite sette gruppi semantici (`Window`, `View`, `Button`, `Selection`, `Tooltip`, `Complementary`, `Header` × Active/Inactive) più `WM` (172 chiavi colore).

PRISM Monet non copia alla cieca valori RGB: esegue una **traduzione semantica dei ruoli cromatici in C++20 puro** (zero dipendenze Java/Kotlin a runtime), preservandone il significato visivo, la gerarchia e la leggibilità WCAG 2.2 nel contesto desktop KDE Plasma 6:

```text
Wallpaper (Wayland / KPackage)
   └─▶ PRISM Seed P06 (Wu → WSMeans 64-bit → Celebi → Score, C++20)
         └─▶ Motore Material 3 Expressive / CMF 2026 (libprism_m3e, C++20)
               ├─ 5 varianti Google moderne (Expressive [default], TonalSpot, Neutral, Vibrant, CMF 1/2 seed)
               └─ Palette funzionali triadiche da singolo seed (0 colori arbitrari: p_G = R(+120°)·p_R, p_Y = p_R + p_G)
                     └─▶ Traduttore Semantico KDE 5.3.9 + RMCC v2 (libprism_rmcc, T0..T100 WCAG 2.2)
                           └─▶ Catalogo atomico SHA-256 + Live Controller (D-Bus, Prewarm, Sovranità utente)
```

### Grammatica Semantica Material 3 Expressive → KDE Plasma 6 (`5.3.9`)

| Contesto KDE | Active | Inactive | Senso Semantico |
| :--- | :--- | :--- | :--- |
| **`Colors:Window`** | `surface` / `on_surface` | `surface` / `on_surface_variant` | Piano base della finestra |
| **`Colors:View`** | `surface_container_lowest` / `on_surface` | `surface_container_lowest` / `on_surface_variant` | Viste contenuti e liste (`BackgroundAlternate = surface_container_low`) |
| **`Colors:Header` & `WM`** | `surface_container_high` / `on_surface` | `surface` / `on_surface_variant` | Stacco netto tra finestra attiva e finestra inattiva |
| **`Colors:Button`** | `surface_container_high` / `on_surface` | `surface_container` / `on_surface_variant` | Controlli neutri elevati, zero collisione con `Selection[Inactive]` |
| **`Colors:Selection`** | `primary` / `on_primary` | `secondary_container` / `on_secondary_container` | Selezione attiva decisa + selezione inattiva tonale |
| **`Colors:Tooltip`** | `inverse_surface` / `inverse_on_surface` | `inverse_surface` / `opposite.on_surface_variant` | Tooltip inverso nativo Material (`ForegroundLink = inverse_primary`) |
| **`Colors:Complementary`** | Light: `inverse_surface` · Dark: `surface_container_highest` | Light: `inverse_surface` · Dark: `surface_container_highest` | Pannelli scuri a contrasto in Light; scuro elevato (mai bianco) in Dark |
| **Stati funzionali** | `positive` (verde), `warning` (ambra), `error` (rosso) | Stessa triade da singolo seed | Legge vettoriale pura da `error` (`+120°`, `p_R+p_G`, 0 colori fissi), ≥ 4.5:1 AA da `RMCC v2` |

## Caratteristiche principali

- **Core cromatico 100% C++20**: parità bit-exact con Google Material Color Utilities (`576/576` combinazioni = `33.984/33.984` ruoli verificati contro il Kotlin upstream) + garante conservativo `RMCC v2` su `TonalPalette` continua (`T0..T100`).
- **Catalogo atomico e Prewarm in background**: salva coppie Light/Dark per digest SHA-256 dello sfondo e `recipe_id` (`static-<sha256>`). Pre-cataloga la galleria sfondi a bassa priorità (`nice 19`, `ionice -c 3`) solo dopo che lo sfondo attivo è `READY`, con preemption immediata (`INTERACTIVE > PREWARM`) su cambio sfondo.
- **Reattività e basso consumo**:
  - Aggancio D-Bus a `org.kde.plasmashell` (`wallpaperChanged`) + `QFileSystemWatcher` su `~/.config/kdeglobals` (~350 ms su cambio schema colore).
  - Polling adattivo di sicurezza (`30 s` in idle con D-Bus connesso, `5 s` in transizione, configurabile con `PRISM_MONET_POLL_MS`).
- **Sovranità utente e resilienza**:
  - Se utilizzi un altro schema (es. Breeze), PRISM pubblica gli slot `PrismMonetLight` / `PrismMonetDark` senza toccare `kdeglobals`.
  - Le personalizzazioni manuali (`MANUAL_CHANGE_PRESERVED`) restano protette senza scadenza (no TTL, vedi [CONTRATTO-STATO.md](work/dev/live/CONTRATTO-STATO.md)).
  - Pubblicazione atomica con `fsync`, quarantena automatica dei record corrotti (`.quarantine/`), riconciliazione all'avvio dopo crash e `--restore` pulito.
- **Avvio automatico di default**: servizio utente systemd `prism-monet.service` abilitato su `graphical-session.target`.

> **Perimetro attuale**: sfondi statici (immagini locali e KPackage statici). Il supporto `DayNight` e l'interfaccia di selezione variante/contrasto (`5.4.0` / `6.0.0`) sono pianificati per le prossime release.

---

## Installazione

### 1. Arch Linux / CachyOS / EndeavourOS (pacchetti `.pkg.tar.zst`)

#### Da pacchetti precompilati universali `x86-64-baseline` (GitHub Actions / Releases)
```bash
sudo pacman -U \
  prism-monet-runtime-<ver>-x86_64.pkg.tar.zst \
  prism-monet-live-<ver>-x86_64.pkg.tar.zst
systemctl --user daemon-reload
systemctl --user start prism-monet.service
```
Il pacchetto `prism-monet-live` abilita automaticamente `prism-monet.service` per i login futuri (`systemctl --global enable prism-monet.service`).

#### Compilazione locale da sorgente
```bash
./packaging/prism-monet/build.sh /tmp/prism-build /tmp/prism-out
sudo pacman -U /tmp/prism-out/prism-monet-runtime-*.pkg.tar.zst /tmp/prism-out/prism-monet-live-*.pkg.tar.zst
systemctl --user daemon-reload
systemctl --user start prism-monet.service
```
> **Nota per pacchetti binari destinati ad altri PC**: per garantire compatibilità `x86-64-baseline` universale, costruisci i pacchetti binari su una toolchain Arch standard (es. container `archlinux:base-devel` o `extra-x86_64-build` — vedi [`.github/workflows/build-arch.yml`](.github/workflows/build-arch.yml)). Host CachyOS `x86_64_v3`/`v4` imprimono `x86-64-v3` tramite gli oggetti CRT di sistema.

### 2. Altre distribuzioni Linux (CMake generico, KDE Plasma 6)

Dipendenze di build: `cmake >= 3.28`, `ninja`, `g++` (C++20), `extra-cmake-modules`, `vulkan-headers`, `qt6-base`, `qt6-declarative`, `kconfig`, `libkscreen`, `kpackage`, `kcoreaddons`, `libplasma`, `python3`, `util-linux` (`ionice`).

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

## Utilizzo

1. Apri **Impostazioni di sistema → Colori e temi → Colori** e seleziona **`PRISM Monet Light`** oppure **`PRISM Monet Dark`**.
2. A ogni cambio di sfondo statico, Plasma aggiorna automaticamente la palette.

### Comandi CLI utili

```bash
# Stato del servizio e log live
systemctl --user status prism-monet.service
journalctl --user -u prism-monet.service -f

# Pre-catalogazione manuale della galleria (a bassa priorità)
prism-monet --prewarm
prism-monet --prewarm --dry-run

# Ripristino pulito degli schemi gestiti da PRISM (ferma prima il servizio)
systemctl --user stop prism-monet.service
prism-monet --restore
```

### Variabili d'ambiente principali

| Variabile | Default | Descrizione |
| :--- | :--- | :--- |
| `PRISM_MONET_POLL_MS` | `30000` | Intervallo (ms) del polling di sicurezza in stato idle (`1000..300000`) |
| `PRISM_MONET_PREWARM_ENABLED` | `1` | Imposta `0` per disabilitare il prewarm automatico in background |
| `PRISM_MONET_PREWARM_GALLERY_DIR` | Galleria KDE standard | Directory personalizzata per il prewarm |

---

## Test in ambiente isolato

Tutti i test girano in ambiente isolato (`HOME`/`XDG_*` privati, `QT_QPA_PLATFORM=offscreen`) senza toccare la sessione KDE dell'utente.

### 1. Engine C++20, Parità Golden Google & RMCC v2 (`4` CTest)
```bash
cmake -S work -B /tmp/prism-unit -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
  -DPRISM_BUILD_CLASSIC=OFF -DPRISM_BUILD_M3E=ON -DPRISM_BUILD_RMCC=OFF \
  -DPRISM_BUILD_KDE=OFF -DPRISM_BUILD_SEED=OFF -DPRISM_BUILD_TRANSLATOR=OFF -DPRISM_BUILD_LIVE=OFF
cmake --build /tmp/prism-unit
ctest --test-dir /tmp/prism-unit --output-on-failure
```

### 2. Controller Live, Prewarm e Resilienza (`Q02–Q06`)
```bash
PRISM_LIVE_TEST_SCRATCH=/tmp/prism-test python3 -B work/dev/live/tests/prepara_lab.py
PRISM_LIVE_TEST_SCRATCH=/tmp/prism-test \
  PRISM_LIVE_FROZEN_RUNTIME=/usr/lib/prism-monet \
  python3 -B work/dev/live/tests/test_cumulative_fase3.py
```

---

## Licenze

**PRISM Monet** è rilasciato sotto licenza **`GPL-3.0-or-later`** (vedi [`LICENSE`](LICENSE)) ed è pienamente compatibile con le componenti di terze parti utilizzate:

- **Codice PRISM Monet (C++20, `libprism_rmcc`, orchestrazione, controller live, unit systemd, script runtime, test, packaging) e integrazione KDE Plasma**: **`GPL-3.0-or-later`** (include adattamenti da KDE Plasma `PackageFinder`, `GPL-2.0-or-later`).
- **Algoritmi Material Color Utilities (`libprism_m3e`: `Wu`/`WSMeans`/`Celebi`/`Score`, `HCT`/`CAM16`, `Blend.harmonize`, Material 3 Expressive / CMF 2026)** (Google LLC e contributori): **`Apache-2.0`** (vedi [`work/dev/material/LICENSE`](work/dev/material/LICENSE) e [`THIRD-PARTY-NOTICES.md`](THIRD-PARTY-NOTICES.md)).
