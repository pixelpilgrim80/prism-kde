# PRISM Monet for KDE Plasma 6

**PRISM Monet** genera e applica automaticamente schemi colore Material/Monet (**PRISM Monet Light** e **PRISM Monet Dark**) coerenti con lo sfondo statico attivo su **KDE Plasma 6 (Wayland)**, rispettando pienamente le scelte manuali dell'utente.

## Filosofia e Architettura

Android/Material e KDE Plasma parlano due "lingue cromatiche" diverse: il sistema dinamico di Material ragiona per ruoli e superfici pensati per dispositivi mobili/ChromeOS (`primary`, `surfaceContainer`, `onSurfaceVariant`, ecc.), mentre il desktop KDE Plasma modella l'interfaccia tramite gruppi semantici propri (`Colors:Window`, `Colors:View`, `Colors:Button`, `Colors:Header`, `Colors:Complementary`, `WM`).

PRISM Monet non si limita a copiare colori RGB: esegue una **traduzione semantica dei ruoli cromatici** in **C++20** preservandone il significato visivo, la gerarchia e il contrasto nel contesto desktop KDE:

```text
Wallpaper (Wayland / KPackage)
   └─▶ PRISM Seed P06 (Wu → Wsmeans → Celebi → Score, C++20)
         └─▶ Material 3 Expressive / CMF 2026 Engine C++20 (libprism_m3e: 5 varianti + palette T0..T100)
               └─▶ Semantic Role Translator + RMCC v2 (libprism_rmcc: garanzia WCAG 2.2 KDE Light/Dark)
                     └─▶ Catalogo atomico per digest + Live Controller (D-Bus, prewarm, tutela scelte manuali)
```

## Caratteristiche principali

- **Core cromatico deterministico**: estrazione seed e generazione palette/schemi Light & Dark isolati in catalogo per digest SHA-256 e `recipe_id` (`static-<sha256>`).
- **Catalogazione preventiva (Prewarm)**: pre-cataloga in background a bassa priorità (`nice 19`, `ionice -c 3`) tutti gli sfondi della galleria solo dopo che lo sfondo attivo è `READY`, con preemption immediata (`INTERACTIVE > PREWARM`) in caso di cambio sfondo.
- **Reattività e basso consumo**:
  - Aggancio D-Bus a `org.kde.plasmashell` (`wallpaperChanged`) + `QFileSystemWatcher` su `~/.config/kdeglobals` (~350 ms su cambio schema colore).
  - Polling adattivo di sicurezza (`30 s` in idle con D-Bus connesso, `5 s` in transizione, configurabile con `PRISM_MONET_POLL_MS`).
- **Sovranità utente e resilienza**:
  - Se utilizzi un altro schema (es. Breeze), PRISM pubblica gli slot `PrismMonetLight` / `PrismMonetDark` senza toccare `kdeglobals`.
  - Le personalizzazioni manuali (`MANUAL_CHANGE_PRESERVED`) restano protette senza scadenza finché non scegli diversamente (vedi [CONTRATTO-STATO.md](work/dev/live/CONTRATTO-STATO.md)).
  - Pubblicazione atomica, quarantena automatica dei record corrotti (`.quarantine/`), riconciliazione all'avvio dopo crash/interruzioni e `--restore` pulito.
- **Avvio automatico di default**: servizio utente systemd `prism-monet.service` legato a `graphical-session.target`.

> **Perimetro attuale**: sfondi statici (immagini locali e KPackage statici). Il supporto `DayNight` è pianificato per una release successiva.

---

## Installazione

### 1. Arch Linux / CachyOS / EndeavourOS (pacchetti `.pkg.tar.zst`)

#### Da release precompilata (universale `x86-64-baseline`)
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
> **Nota per pacchetti binari destinati ad altri PC**: per garantire compatibilità `x86-64-baseline` universale, costruisci i pacchetti binari su una toolchain Arch standard (es. container `archlinux:base-devel` o `extra-x86_64-build` — vedi [`.github/workflows/build-arch.yml`](.github/workflows/build-arch.yml)). Host CachyOS `x86_64_v3`/`v4` imprimono `x86-64-v3` tramite `/usr/lib/Scrt1.o`.

### 2. Altre distribuzioni Linux (CMake generico, KDE Plasma 6)

Dipendenze di build: `cmake >= 3.28`, `ninja`, `g++` (C++20), `extra-cmake-modules`, `qt6-base`, `qt6-declarative`, `kconfig`, `libkscreen`, `kpackage`, `kcoreaddons`, `libplasma`, `python3`, `util-linux` (`ionice`).

```bash
cmake -S work -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/usr \
  -DPRISM_MONET_RELEASE=5.3.0 \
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

1. Apri **Impostazioni di sistema → Aspetto → Colori** e seleziona **`PRISM Monet Light`** oppure **`PRISM Monet Dark`**.
2. A ogni cambio di sfondo statico, Plasma aggiorna automaticamente la palette.

### Comandi CLI utili

```bash
# Stato del servizio e log live
systemctl --user status prism-monet.service
journalctl --user -u prism-monet.service -f

# Pre-catalogazione manuale della galleria (a bassa priorità)
prism-monet --prewarm
prism-monet --prewarm --dry-run

# Ripristino pulito degli schemi gestiti da PRISM (dopo aver fermato il servizio)
systemctl --user stop prism-monet.service
prism-monet --restore
```

### Variabili d'ambiente principali

| Variabile | Default | Descrizione |
|---|---|---|
| `PRISM_MONET_POLL_MS` | `30000` | Intervallo (ms) del polling di sicurezza in stato idle (`1000..300000`) |
| `PRISM_MONET_PREWARM_ENABLED` | `1` | Imposta `0` per disabilitare il prewarm automatico in background |
| `PRISM_MONET_PREWARM_GALLERY_DIR` | galleria KDE standard | Directory personalizzata per il prewarm |

---

## Test in ambiente isolato

Tutti i test girano in ambiente isolato (`HOME`/`XDG_*` privati, `QT_QPA_PLATFORM=offscreen`) senza toccare la sessione KDE dell'utente:

```bash
PRISM_LIVE_TEST_SCRATCH=/tmp/prism-test python3 -B work/dev/live/tests/prepara_lab.py
PRISM_LIVE_TEST_SCRATCH=/tmp/prism-test \
  PRISM_LIVE_FROZEN_RUNTIME=/usr/lib/prism-monet \
  python3 -B work/dev/live/tests/test_cumulative_fase3.py
```

---

## Licenze

**PRISM Monet** è rilasciato sotto licenza **`GPL-3.0-or-later`** (vedi [`LICENSE`](LICENSE)) ed è pienamente compatibile con le componenti di terze parti utilizzate:

- **Codice PRISM Monet (C++20, orchestrazione, controller live, unit systemd, script runtime, test, packaging) e integrazione KDE Plasma**: **`GPL-3.0-or-later`** (include adattamenti da KDE Plasma `PackageFinder`, `GPL-2.0-or-later`).
- **Material Color Utilities e algoritmi HCT/CAM16/TonalSpot** (Google LLC e contributori): **`Apache-2.0`** (vedi [`work/dev/material/LICENSE`](work/dev/material/LICENSE) e [`THIRD-PARTY-NOTICES.md`](THIRD-PARTY-NOTICES.md)).
