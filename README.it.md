# PRISM Monet for KDE Plasma 6

**[English](README.md)** | **Italiano** | **[Español](README.es.md)**

**PRISM Monet** genera e applica automaticamente schemi colore Material 3 Expressive / Monet (**PRISM Monet Light** e **PRISM Monet Dark**) derivati dallo sfondo statico attivo su **KDE Plasma 6 (Wayland)**, unendo coerenza semantica, rigore geometrico e piena sovranità dell'utente.

---

## Filosofia: tradurre tra due grammatiche cromatiche

Android Material e KDE Plasma 6 non differiscono solo per la tavolozza: parlano due **grammatiche cromatiche formali** distinte:

- **Material 3 Expressive** modella interfacce mobile e ChromeOS tramite piani di elevazione (`surface_container_lowest` → `highest`), superfici inverse (`inverse_surface`, `inverse_on_surface`, `inverse_primary`) e intenzione del componente (`primary`, `secondary_container`, `tertiary`, `error`).
- **KDE Plasma 6 (`KColorScheme` / KWin / Kirigami)** modella un desktop multi-finestra tramite sette gruppi contenitore semantici (`Window`, `View`, `Button`, `Selection`, `Tooltip`, `Complementary`, `Header` × Active/Inactive) più `WM` — **172 slot colore concreti**.

Copiare valori RGB grezzi da un sistema all'altro ne altera il significato. **PRISM Monet** esegue una **traduzione semantica in C++20 puro** (zero dipendenze Java/Kotlin a runtime): ogni ruolo cromatico viene tradotto affinché gerarchia visiva, stacco finestra attiva/inattiva, leggibilità degli stati e segnali funzionali conservino lo stesso *senso* nel contesto desktop KDE Plasma.

---

## Geometria dello spazio cromatico & Modello vettoriale da singolo seed (`5.3.10`)

Il motore opera nello spazio percettivo cilindrico **HCT** (*Hue, Chroma, Tone*), $(H, C, T)$, che ammette una rappresentazione vettoriale cartesiana equivalente in $\mathbb{R}^3$:

$$\vec{v} = (C\cos H,\; C\sin H,\; T) \in \mathbb{R}^3$$

Questa decomposizione separa ortogonalmente l'**identità cromatica** (il piano orizzontale 2D $(H, C)$) dalla **luminanza e dal contrasto** (l'asse verticale $T \in [0, 100]$).

### Zero colori arbitrari, zero angoli arbitrari
A partire da un **unico seed** $S_1$ estratto dallo sfondo, `libprism_m3e` determina le cinque famiglie principali Material e il vettore nativo di errore $\vec{p}_R = (H_{\text{err}}, C_{\text{err}})$ (con $H_{\text{err}} \in [12^\circ, 32^\circ]$). Sfruttando l'invarianza rotazionale sul piano cromatico $(H, C)$, le altre due famiglie funzionali (`positive` / verde e `warning` / ambra-giallo) risultano **univocamente determinate** da due operazioni elementari di algebra lineare:

1. **Simmetria triadica (rotazione $C_3$ di $+120^\circ$)**:
   $$\vec{p}_G = R(+120^\circ)\,\vec{p}_R = (H_{\text{err}} + 120^\circ,\; C_{\text{err}}) \qquad (\text{positive / verde})$$
2. **Somma vettoriale esatta (legge additiva rosso + verde = giallo)**:
   $$\vec{p}_Y = \vec{p}_R + \vec{p}_G = (H_{\text{err}} + 60^\circ,\; C_{\text{err}}) \qquad (\text{warning / ambra-giallo})$$
   Poiché $\|\vec{p}_R\| = \|\vec{p}_G\| = C_{\text{err}}$ e l'angolo tra loro è esattamente $120^\circ$, si ha $\|\vec{p}_R + \vec{p}_G\| = \sqrt{2C^2 + 2C^2\cos 120^\circ} = C_{\text{err}}$: non occorre alcun fattore di normalizzazione né alcuna costante arbitraria.

### Sollevamento ortogonale lungo $T$ (`RMCC v2`)
Sul piano cromatico 2D i tre vettori $(\vec{p}_R, \vec{p}_Y, \vec{p}_G)$ sono linearmente dipendenti (due qualsiasi generano $\mathbb{R}^2$, e il solo $\vec{p}_R$ genera l'intera triade). Il risolutore tonale e **`libprism_rmcc` (RMCC v2)** sollevano poi ciascun vettore ortogonalmente lungo l'asse verticale $T \in [0, 100]$ rispetto al piano di ogni superficie KDE (Light o Dark):
- In $\mathbb{R}^3$, la triade sollevata è **linearmente indipendente** ($\det(\vec{v}_R, \vec{v}_Y, \vec{v}_G) \neq 0$), garantendo tre segnali funzionali percettivamente distinti.
- `RMCC v2` opera esclusivamente lungo la `TonalPalette(H, C)` continua (`T0..T100`) di ogni ruolo, garantendo **WCAG 2.2 AA (`≥ 4.5:1`) / AAA (`≥ 7.0:1`)** senza mai deformare $H$ né $C$.

---

## Architettura e mappatura semantica (`5.3.10`)

```text
Wallpaper (Wayland / KPackage)
   └─▶ PRISM Seed P06 (Wu → WSMeans 64-bit → Celebi → Score, C++20)
         └─▶ Motore Material 3 Expressive / CMF 2026 (libprism_m3e, C++20)
               ├─ 5 varianti Google moderne (Expressive [default], TonalSpot, Neutral, Vibrant, CMF 1/2 seed)
               └─ Palette funzionali triadiche da singolo seed (0 colori fissi: p_G = R(+120°)·p_R, p_Y = p_R + p_G)
                     └─▶ Traduttore Semantico KDE 5.3.10 + RMCC v2 (libprism_rmcc, T0..T100 WCAG 2.2)
                           └─▶ Catalogo atomico SHA-256 + Live Controller (D-Bus, Prewarm, Sovranità utente)
```

| Contesto KDE | Active | Inactive | Ruolo Semantico in KDE Plasma 6 |
| :--- | :--- | :--- | :--- |
| **`Colors:Window`** | `surface` / `on_surface` | `surface` / `on_surface_variant` | Piano base della finestra |
| **`Colors:View`** | `surface_container_lowest` / `on_surface` | `surface_container_lowest` / `on_surface_variant` | Viste contenuti e liste (`BackgroundAlternate = surface_container_low`) |
| **`Colors:Header` & `WM`** | `surface_container_high` / `on_surface` | `surface` / `on_surface_variant` | Stacco netto di superficie tra finestra attiva e inattiva |
| **`Colors:Button`** | `surface_container_high` / `on_surface` | `surface_container` / `on_surface_variant` | Controlli neutri elevati, zero collisione con `Selection[Inactive]` |
| **`Colors:Selection`** | `primary` (`alt: primary_dim`) / palette completa 10 ruoli | `primary_container` / palette completa 10 ruoli | Tavolozza semantica e funzionale completa su Selection, garantita `≥ 4.5:1` AA da `RMCC v2` |
| **`Colors:Tooltip`** | `inverse_surface` / `opposite.on_surface` | `inverse_surface` / `opposite.on_surface_variant` | Tooltip inverso nativo Material (`ForegroundLink = inverse_primary`, `Normal > Inactive`) |
| **`Colors:Complementary`** | Light: `inverse_surface` · Dark: `surface_container_highest` | Light: `inverse_surface` · Dark: `surface_container_highest` | Pannelli scuri a contrasto in Light; scuro elevato (mai bianco) in Dark |
| **Stati funzionali** | `positive` (verde), `warning` (ambra), `error` (rosso) | Stessa triade da singolo seed | Derivazione vettoriale pura da `error`, garantita `≥ 4.5:1` AA da `RMCC v2` |

---

## Caratteristiche principali

- **Core deterministico 100% C++20**: parità bit-exact con Google Material Color Utilities (`576/576` combinazioni = `33.984/33.984` ruoli verificati contro il Kotlin upstream) + `RMCC v2` verificato su `60/60` schemi KDE (`8.520` slot, `0` violazioni AA, `0 UNSAT`).
- **Catalogo atomico per digest e Prewarm C++20 persistente**: conserva coppie Light/Dark per SHA-256 dello sfondo e `recipe_id` (`static-<sha256>`). Usa un runtime in-process zero-copy e un worker headless C++20 persistente (`--batch-jsonl`, senza `Qt6::Widgets`, ~58 ms/sfondo) a bassa priorità (`nice 19`, `ionice -c 3`) includendo anche le cartelle `SlidePaths` della Presentazione, con preemption immediata (`INTERACTIVE > PREWARM`).
- **Reattività a bassissimo consumo**: aggancio D-Bus a `org.kde.plasmashell` (`wallpaperChanged`), micro-probe D-Bus asincrono in-process a 1 Hz per `org.kde.slideshow` (~0% CPU in idle), iscrizione `KNightTime` (`org.kde.NightTime.Manager`) + timer di transizione per `#day-night`, `QFileSystemWatcher` su `~/.config/kdeglobals` (~350 ms) e `~/.cache/plasma_engine_potd/`, più polling adattivo di sicurezza (`30 s` idle, `5 s` in transizione; `PRISM_MONET_POLL_MS`).
- **Sovranità utente e resilienza**:
  - Gli schemi estranei (es. Breeze) non vengono mai sovrascritti; PRISM aggiorna solo i propri slot `PrismMonetLight` / `PrismMonetDark`.
  - Le modifiche manuali (`MANUAL_CHANGE_PRESERVED`) restano protette senza scadenza (no TTL, vedi [CONTRATTO-STATO.md](work/dev/live/CONTRATTO-STATO.md)).
  - Scritture atomiche con `fsync`, quarantena forense automatica (`.quarantine/`), riconciliazione all'avvio dopo crash e `--restore` pulito.
- **Avvio automatico**: servizio utente systemd `prism-monet.service` abilitato su `graphical-session.target`.

> **Perimetro attuale**: plugin sfondo statici e deterministici di KDE Plasma 6 — **Immagine** (`org.kde.image`, PNG/JPEG/WebP statico, KPackage statici e `#day-night` con orario solare automatico o manuale via `KNightTime`), **Presentazione** (`org.kde.slideshow`, tracciamento D-Bus 1 Hz + prewarm `SlidePaths`), **Colore semplice** (`org.kde.color`, seed esatto), **Affiancato** (`org.kde.tiled`), **Immagine del giorno** (`org.kde.potd`, osservazione cache locale) e **Haenau** (`org.kde.haenau`, SVGZ). Sfondi animati continui (`Hunyango`, video) e selezione interattiva di variante/contrasto sono pianificati per le release successive.

---

## Installazione

### 1. Arch Linux / CachyOS / EndeavourOS (`.pkg.tar.zst`)

#### Da pacchetti precompilati universali `x86-64-baseline` (GitHub Actions / Releases)
```bash
sudo pacman -U \
  prism-monet-runtime-<ver>-x86_64.pkg.tar.zst \
  prism-monet-live-<ver>-x86_64.pkg.tar.zst
systemctl --user daemon-reload
systemctl --user start prism-monet.service
```
`prism-monet-live` abilita globalmente `prism-monet.service` per i futuri login grafici (`systemctl --global enable prism-monet.service`).

#### Compilazione locale da sorgente
```bash
./packaging/prism-monet/build.sh /tmp/prism-build /tmp/prism-out
sudo pacman -U /tmp/prism-out/prism-monet-runtime-*.pkg.tar.zst /tmp/prism-out/prism-monet-live-*.pkg.tar.zst
systemctl --user daemon-reload
systemctl --user start prism-monet.service
```
> **Pacchetti binari ridistribuibili**: compila su una toolchain Arch standard (`archlinux:base-devel` o `extra-x86_64-build` — vedi [`.github/workflows/build-arch.yml`](.github/workflows/build-arch.yml)) per garantire binari ELF universali `x86-64-baseline`. Gli host CachyOS `x86_64_v3`/`v4` imprimono `x86-64-v3` tramite gli oggetti CRT di sistema.

### 2. Altre distribuzioni Linux (CMake generico, KDE Plasma 6)

Dipendenze di build: `cmake >= 3.28`, `ninja`, `g++` (C++20), `extra-cmake-modules`, `vulkan-headers`, `qt6-base`, `qt6-declarative`, `qt6-svg`, `kconfig`, `libkscreen`, `kpackage`, `kcoreaddons`, `libplasma`, `knighttime`, `python3`, `util-linux` (`ionice`).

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

## Utilizzo e CLI

1. Apri **Impostazioni di sistema → Colori e temi → Colori** e seleziona **`PRISM Monet Light`** oppure **`PRISM Monet Dark`**.
2. A ogni cambio di sfondo statico, Plasma aggiorna automaticamente la palette attiva.

```bash
# Stato del servizio e log in tempo reale
systemctl --user status prism-monet.service
journalctl --user -u prism-monet.service -f

# Pre-catalogazione manuale della galleria (bassa priorità)
prism-monet --prewarm
prism-monet --prewarm --dry-run

# Ripristino pulito degli schemi gestiti da PRISM (ferma prima il servizio)
systemctl --user stop prism-monet.service
prism-monet --restore
```

| Variabile d'ambiente | Default | Descrizione |
| :--- | :--- | :--- |
| `PRISM_MONET_POLL_MS` | `30000` | Intervallo (ms) del polling di sicurezza in stato idle (`1000..300000`) |
| `PRISM_MONET_PREWARM_ENABLED` | `1` | Imposta `0` per disabilitare il prewarm automatico in background |
| `PRISM_MONET_PREWARM_GALLERY_DIR` | Galleria KDE standard | Directory personalizzata per il prewarm |

---

## Verifica e test in ambiente isolato

Tutti i test girano in ambienti temporanei isolati (`HOME`/`XDG_*` privati, `QT_QPA_PLATFORM=offscreen`) senza alterare la sessione KDE dell'utente.

### 1. Engine C++20, Identità Vettoriali, Golden Google & RMCC v2 (`4` CTest)
```bash
cmake -S work -B /tmp/prism-unit -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DPRISM_BUILD_DESKTOP=OFF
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

## Licenze e compatibilità giuridica

**PRISM Monet** è rilasciato sotto licenza **`GPL-3.0-or-later`** (vedi [`LICENSE`](LICENSE)). Ogni componente inclusa o adattata utilizza una licenza giuridicamente compatibile con la ridistribuzione sotto `GPL-3.0-or-later`, e tutte le note di attribuzione richieste vengono installate anche nei pacchetti binari (`/usr/share/licenses/prism-monet-runtime/`):

- **Codice originale C++20 PRISM Monet** (modello triadico da singolo seed, traduttore semantico KDE `5.3.10`, `libprism_rmcc`, controller live, unit systemd, script runtime, suite di test, packaging): **`GPL-3.0-or-later`**.
- **Adattamenti da KDE Plasma `PackageFinder`** (Paolo Capriotti, Fushan Wen): **`GPL-2.0-or-later`** (combinati sotto `GPL-3.0-or-later`; testo originale in [`licenses/GPL-2.0-or-later.txt`](licenses/GPL-2.0-or-later.txt)).
- **Algoritmi Google Material Color Utilities** (`Wu`/`WSMeans`/`Celebi`/`Score`, `HCT`/`CAM16`, `Blend.harmonize`, Material 3 Expressive / CMF 2026): **`Apache-2.0`** (pienamente compatibile con GPLv3+; testo completo e notice in [`licenses/APACHE-2.0.txt`](licenses/APACHE-2.0.txt) e [`licenses/MATERIAL-NOTICE.txt`](licenses/MATERIAL-NOTICE.txt)).
- **Formule dello spazio percettivo OKLab** (Björn Ottosson): **`MIT` / Pubblico Dominio**.

Dettagli completi e attribuzioni in [`THIRD-PARTY-NOTICES.md`](THIRD-PARTY-NOTICES.md).
