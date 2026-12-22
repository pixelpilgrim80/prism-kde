# PRISM Monet for KDE Plasma 6 (`v5.4.5`)

**[English](README.md)** | **Italiano** | **[Español](README.es.md)**

**PRISM Monet** è un motore cromatico deterministico in **C++20 puro** e servizio utente per **KDE Plasma 6 (Wayland)** che deriva e applica schemi colore Material 3 Expressive / Monet (**PRISM Monet Light** e **PRISM Monet Dark**) dallo sfondo attivo su tutti i plugin deterministici di Plasma 6 — unendo traduzione semantica formale, geometria percettiva, efficienza su pura CPU e piena sovranità dell'utente.

---

## Filosofia: tradurre tra due grammatiche cromatiche

Android Material e KDE Plasma 6 non differiscono soltanto per la tavolozza: incarnano due **grammatiche cromatiche formali** distinte:

- **Material 3 Expressive** modella interfacce mobile e ChromeOS tramite piani di elevazione (`surface_container_lowest` → `highest`), superfici inverse (`inverse_surface`, `inverse_primary`) e intenzione del componente (`primary`, `secondary_container`, `tertiary`, `error`).
- **KDE Plasma 6 (`KColorScheme` / KWin / Kirigami)** modella un desktop multi-finestra tramite sette gruppi contenitore semantici (`Window`, `View`, `Button`, `Selection`, `Tooltip`, `Complementary`, `Header` × Active/Inactive) più `WM` — **172 slot colore concreti**.

Copiare valori RGB grezzi da una grammatica all'altra ne distrugge il significato. **PRISM Monet** separa il problema su due livelli formali:
1. **Semantica delle superfici (Pass 1):** ciascun piano contenitore KDE definisce un contesto spaziale e funzionale distinto (superfici normali, superfici inverse, selezione cromatica).
2. **Fedeltà di testi e stati (Pass 2):** ogni ruolo di testo, decorazione e stato funzionale conserva la propria identità cromatica 2D $(H, C)$ e si solleva ortogonalmente lungo l'asse di luminanza $T$ per garantire leggibilità WCAG e gerarchia stretta (`ForegroundNormal > ForegroundInactive`) rispetto alla superficie sottostante.

L'intera computazione gira in **C++20 puro** (zero dipendenze Java/Kotlin a runtime, zero risveglio GPU).

---

## Geometria dello spazio cromatico e modello vettoriale da singolo seed

Il motore opera nello spazio percettivo cilindrico **HCT** (*Hue, Chroma, Tone*), $(H, C, T)$, che ammette una rappresentazione vettoriale cartesiana equivalente in $\mathbb{R}^3$:

$$\vec{v} = (C\cos H,\; C\sin H,\; T) \in \mathbb{R}^3$$

Questa decomposizione disaccoppia ortogonalmente l'**identità cromatica** (il piano orizzontale 2D $(H, C)$) dalla **luminanza e dal contrasto WCAG** (l'asse verticale $T \in [0, 100]$).

### Zero colori arbitrari, zero angoli arbitrari
A partire da un **unico seed** $S_1$ (estratto dall'immagine tramite `Wu → WSMeans 64-bit → Celebi → Score`, oppure assunto in forma esatta in `org.kde.color`), `libprism_m3e` determina le cinque famiglie principali Material e il vettore nativo di errore $\vec{p}_R = (H_{\text{err}}, C_{\text{err}})$ (con $H_{\text{err}} \in [12^\circ, 32^\circ]$). Sfruttando l'invarianza rotazionale sul piano cromatico $(H, C)$, le altre due famiglie funzionali (`positive` / verde e `warning` / ambra-giallo) risultano **univocamente determinate** da due operazioni elementari di algebra lineare:

1. **Simmetria triadica (rotazione $C_3$ di $+120^\circ$)**:
   $$\vec{p}_G = R(+120^\circ)\,\vec{p}_R = (H_{\text{err}} + 120^\circ,\; C_{\text{err}}) \qquad (\text{positive / verde})$$
2. **Somma vettoriale esatta (legge additiva rosso + verde = giallo)**:
   $$\vec{p}_Y = \vec{p}_R + \vec{p}_G = (H_{\text{err}} + 60^\circ,\; C_{\text{err}}) \qquad (\text{warning / ambra-giallo})$$
   Poiché $\|\vec{p}_R\| = \|\vec{p}_G\| = C_{\text{err}}$ e l'angolo tra loro è esattamente $120^\circ$, si ottiene $\|\vec{p}_R + \vec{p}_G\| = \sqrt{2C^2 + 2C^2\cos 120^\circ} = C_{\text{err}}$ senza alcun fattore di normalizzazione né alcuna costante arbitraria.

### Sollevamento ortogonale lungo $T$ (`RMCC v2`)
Sul piano cromatico 2D i tre vettori $(\vec{p}_R, \vec{p}_Y, \vec{p}_G)$ sono linearmente dipendenti (il solo $\vec{p}_R$ genera l'intera triade). **`libprism_rmcc` (RMCC v2)** solleva poi ciascun ruolo ortogonalmente lungo la propria `TonalPalette(H, C)` continua (`T0..T100`) rispetto al piano di ogni superficie KDE (Light o Dark):
- In $\mathbb{R}^3$, la triade sollevata è **linearmente indipendente** ($\det(\vec{v}_R, \vec{v}_Y, \vec{v}_G) \neq 0$), garantendo tre segnali funzionali percettivamente distinti.
- `RMCC v2` è strettamente conservativo: gli slot già conformi restano inalterati; gli slot non conformi cercano il minimo spostamento tonale $\Delta T$ che garantisce **WCAG 2.2 AA (`≥ 4.5:1` testi, `≥ 3.0:1` decorazioni)** o **AAA (`≥ 7.0:1`)** senza mai deformare $H$ né $C$.
- Ogni gruppo Active KDE soddisfa l'invariante di gerarchia visiva $\mathrm{CR}(\text{ForegroundNormal}, \text{bg}) \ge \mathrm{CR}(\text{ForegroundInactive}, \text{bg})$.

---

## Architettura e mappatura semantica (`5.4.5`)

```text
Sorgente Sfondo KDE Plasma 6 (D-Bus / KNightTime / Cache PotD / SVGZ / Colore semplice)
   └─▶ Worker C++20 Headless Fuso (prism-monet-translator --image / --batch-jsonl, solo Qt6::Gui)
         ├─ Estrazione Seed P06 (Wu → WSMeans 64-bit → Celebi → Score, 12.544 px) o seed esatto PRISM-COLOR
         ├─ Motore Material 3 Expressive / CMF 2026 (libprism_m3e, C++20)
         │     ├─ 5 varianti Google moderne (Expressive [default], TonalSpot, Neutral, Vibrant, CMF 1/2 seed)
         │     └─ Palette funzionali triadiche da singolo seed (0 colori fissi: p_G = R(+120°)·p_R, p_Y = p_R + p_G)
         └─ Traduttore Semantico KDE (grammatica 5.3.10, 172 slot) + RMCC v2 (libprism_rmcc, T0..T100 WCAG 2.2)
               └─▶ Catalogo Atomico SHA-256 In-Process Zero-Copy + Controller Live (D-Bus, Prewarm, Sovranità utente)
```

### Mappatura Semantica KDE (172 Slot Concreti, Grammatica `5.3.10`)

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

## Copertura plugin sfondo KDE Plasma 6 (`5.4.5`)

| Plugin Plasma 6 | ID Plugin | Stato | Meccanismo deterministico |
| :--- | :--- | :---: | :--- |
| **Immagine** | `org.kde.image` | **Supportato** | PNG, JPEG, WebP statico, KPackage statici (`#light`, `#dark`, palette Plasma) e **`#day-night`** via **`KNightTime`** (`KDarkLightScheduleProvider` sia per orario solare automatico `Location` sia per orari manuali `Times`, con fallback `DarkLightScheduleState` e timer esatto sul punto medio di alba/tramonto). |
| **Presentazione** | `org.kde.slideshow` | **Supportato** | Micro-probe D-Bus asincrono in-process a 1 Hz (`org.kde.PlasmaShell.wallpaper(screen)`, ~0% CPU in idle, reazione in ~1 s su cambio slide automatico o *"Immagine sfondo successiva"*) + prewarm automatico delle cartelle `SlidePaths`. |
| **Colore semplice** | `org.kde.color` | **Supportato** | Descrittore immutabile da 23 byte (`PRISM-COLOR:0xFFRRGGBB\n`): bypassa quantizzazione Wu e filtro chroma così qualsiasi colore — inclusi grigi neutri, nero e bianco — genera direttamente $S_1$ senza fallback blu. |
| **Affiancato** | `org.kde.tiled` | **Supportato** | File immagine locali statici (PNG, JPEG, WebP statico). |
| **Immagine del giorno** | `org.kde.potd` | **Supportato** | Risoluzione in sola lettura della cache locale `plasma_engine_potd` (`apod`, `bing:<WxH>` adattato allo schermo, voci datate `provider:YYYY-MM-DD`) + `QFileSystemWatcher` live. |
| **Haenau** | `org.kde.haenau` | **Supportato** | Decodifica SVGZ nativa del vettoriale a tavolozza fissa `wallpaper.svgz` (`0xFF0224F3`). |
| **Hunyango** e animazioni continue | `org.kde.hunyango`, WebP/GIF animati | **Deliberatamente fuori perimetro** | La randomizzazione continua non deterministica (`Math.random()` in RAM QML, non esposta su D-Bus) e gli asset animati per frame sono intenzionalmente esclusi per preservare stabilità visiva e autorità deterministica dello stato. |

---

## Caratteristiche principali e garanzie ingegneristiche

- **Core deterministico 100% C++20**: parità bit-exact con Google Material Color Utilities (`576/576` combinazioni = `33.984/33.984` ruoli verificati contro il Kotlin upstream) + `RMCC v2` verificato su `60/60` schemi KDE (`8.520` slot, `420/420` gruppi Active soddisfano `Normal >= Inactive`, `0` violazioni AA, `0 UNSAT`).
- **Worker persistente pura CPU & runtime zero-copy**: orchestrazione in-process (`prewarm.py` / `tentativo.py` / `produttore.py`), cache `build_sha256` per firma `stat`, hashing streaming a blocchi da 1 MiB, zero copie su disco degli sfondi e worker headless C++20 persistente (`prism-monet-translator --batch-jsonl`, solo `Qt6::Gui`, ~58 ms/sfondo) a `nice 19` + `ionice -c 3` con preemption immediata (`INTERACTIVE > PREWARM`).
- **Reattività a bassissimo consumo**: segnali D-Bus (`wallpaperChanged`, `org.kde.NightTime.Manager::Refreshed`), micro-probe D-Bus asincrono 1 Hz per Presentazione, `QFileSystemWatcher` su `~/.config/kdeglobals` (~350 ms) e `~/.cache/plasma_engine_potd/`, timer one-shot esatto per `#day-night`, più polling adattivo di sicurezza (`30 s` idle, `5 s` in transizione; `PRISM_MONET_POLL_MS`).
- **Sovranità utente e resilienza ai crash**:
  - Gli schemi estranei (es. Breeze) non vengono mai sovrascritti; PRISM aggiorna solo i propri slot `PrismMonetLight` / `PrismMonetDark`.
  - Le modifiche manuali (`MANUAL_CHANGE_PRESERVED`) restano protette senza scadenza (no TTL, vedi [CONTRATTO-STATO.md](work/dev/live/CONTRATTO-STATO.md)).
  - Scritture atomiche con `fsync` + `rename`, quarantena forense automatica (`.quarantine/`), riconciliazione all'avvio dopo crash e `--restore` pulito.
- **Avvio automatico**: servizio utente systemd `prism-monet.service` abilitato su `graphical-session.target`.

---

## Installazione

### 1. Arch Linux / CachyOS / EndeavourOS (`.pkg.tar.zst`)

#### Da pacchetti precompilati universali `x86-64-baseline` (GitHub Releases)
```bash
sha256sum -c SHA256SUMS
sudo pacman -U \
  prism-monet-runtime-5.4.5-1-x86_64.pkg.tar.zst \
  prism-monet-live-5.4.5-1-x86_64.pkg.tar.zst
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
2. A ogni cambio di sfondo su qualunque plugin supportato di Plasma 6, la palette attiva si aggiorna automaticamente.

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

- **Codice originale C++20 PRISM Monet** (modello triadico da singolo seed, traduttore semantico KDE, `libprism_rmcc`, worker headless fuso, controller live, unit systemd, script runtime, suite di test, packaging): **`GPL-3.0-or-later`**.
- **Adattamenti da KDE Plasma `PackageFinder`** (Paolo Capriotti, Fushan Wen): **`GPL-2.0-or-later`** (combinati sotto `GPL-3.0-or-later`; testo originale in [`licenses/GPL-2.0-or-later.txt`](licenses/GPL-2.0-or-later.txt)).
- **Algoritmi Google Material Color Utilities** (`Wu`/`WSMeans`/`Celebi`/`Score`, `HCT`/`CAM16`, `Blend.harmonize`, Material 3 Expressive / CMF 2026): **`Apache-2.0`** (pienamente compatibile con GPLv3+; testo completo e notice in [`licenses/APACHE-2.0.txt`](licenses/APACHE-2.0.txt) e [`licenses/MATERIAL-NOTICE.txt`](licenses/MATERIAL-NOTICE.txt)).
- **Formule dello spazio percettivo OKLab** (Björn Ottosson): **`MIT` / Pubblico Dominio**.

Dettagli completi e attribuzioni in [`THIRD-PARTY-NOTICES.md`](THIRD-PARTY-NOTICES.md).
