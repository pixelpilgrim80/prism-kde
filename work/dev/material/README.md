# PRISM Material 5.1 RC

Palette & Role Independent Synthesis Module. This private RC carries the RMCC C++20 experimental profile described below. Legacy commands and technical identifiers are retained.

# Monet KDE — nucleo C++20 di laboratorio (RMCC)

**Stato:** prototipo indipendente, non installabile come tema, non sostituisce il motore C++ preesistente di Monet KDE.

## Obiettivo

Traduzione semantica del modello osservato in `monet-kde-laboratorio-v0.9-misure-percettive.html`:

`RGB seed -> HCT/CAM16 -> TONAL_SPOT/SPEC_2025/PHONE -> ruoli KDE candidati -> contesti concreti -> RMCC -> misure descrittive`.

Il modello restituisce **candidati**, non una certificazione del rendering Qt/KWin o un'implementazione dei ruoli Material DynamicColor. L'assenza di un candidato conforme rimane `UNSAT`, senza scelta silenziosa.

## Moduli

- `hct.hpp / hct.cpp`: conversione RGB↔HCT e sei famiglie TonalSpot; campioni a 14 Tone. Indipendente da Qt/KDE/MCU runtime. Porting dal motore JS del laboratorio v0.9, a sua volta derivato da Material Color Utilities (Apache-2.0).
- `refiner.hpp / refiner.cpp`: 102 posizioni candidate KDE (`8×12 + 6 WM`), associazioni semantiche, WCAG su più contesti, overlay sRGB, scelta RMCC, misure percettive OKLab.
- `main.cpp`: CLI che esporta tabelle tabulate per ruolo, candidati e palette; nessuna scrittura sul sistema.
- `tests/`: invarianti C++ e adattatori JS di confronto opzionali con il sorgente v0.9.

## Compilazione isolata

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j2
ctest --test-dir build --output-on-failure
```

Non è previsto un target `install`; non si esegue `pacman -U` e non si modificano temi KDE.

## Utilizzo

```bash
./build/monet-kde-lab '#4285F4' --mode both --format roles
./build/monet-kde-lab '#4285F4' --mode dark --format tones
./build/monet-kde-lab '#4285F4' --mode both --format palettes
./build/monet-kde-lab '#4285F4' --threshold 7 --scope all
./build/monet-kde-lab '#4285F4' --scope audit
```

Per un batch di seed HEX definiti esplicitamente:

```bash
./scripts/batch-seeds.sh ./build/monet-kde-lab examples/seeds.txt results
```

Il file con i seed contiene una riga `#RRGGBB` per colore. Un elenco di 45 colori deve essere fornito o definito separatamente: il progetto **non inventa** le 45 celle del color picker Firefox/GTK.

## Regola RMCC

Per un ruolo `r`, famiglia semantica fissata `F(r)`, candidati `T` e insieme di sfondi `C(r)`:

1. Calcolare i rapporti `contrast(t,c)` sui valori sRGB effettivi del modello.
2. Conservare soltanto i `t` per cui `contrast(t,c) >= threshold` per **tutti** i contesti `c`.
3. Minimizzare `min_c(contrast(t,c) − threshold)`. In caso di esatta parità: minore distanza dal Tone di base, poi Tone inferiore.
4. Se non esistono candidati conformi, lasciare il valore di base (se disponibile) per la diagnosi, dichiarare `UNSAT`, **non certificarlo**.
5. Misurare Chroma/Tone effettivi, `ΔE OKLab×100` dal seed e dal colore correlato, senza usarli come voto estetico automatico.

Le soglie globali `--threshold` costituiscono **scenari**. Non simulano le eccezioni e i requisiti per testo grande, disabilità o componenti specifici. I ruoli non testuali non sono certificati. `--scope audit` lascia intatti i colori iniziali; `--scope missing` raffina soltanto i quattro ruoli aggiunti; `--scope all` tutte le assegnazioni testuali.

## Provenienza e limiti

Sorgente di riferimento: laboratorio v0.9, SHA-256:
`0d710baaaecec3b40f0ada1471093856eb64f836be7e5c9e2df56db2bb6d85dc`

Nel confronto di prova contro le funzioni JS del laboratorio v0.9, con 25 seed e due modalità, sono risultati identici i **7.700 campioni RGB** e le **5.100 coppie ruolo/Tone/HEX finali**. Questa è una verifica dei risultati del modello HTML, non una prova di corrispondenza bit-per-bit delle operazioni floating-point né una certificazione verso Android/Java o Qt/KWin.

Le famiglie ausiliarie sono seed fissi: blu `#4285F4`, viola **sperimentale** `#A142F4`, rosso `#EA4335`, verde `#34A853`, giallo `#FBBC05`. Il colore degli errori resta dalla famiglia Error del seed principale, come nella v0.9.

Contesti disponibili: BackgroundNormal, BackgroundAlternate, un campione HTML modellato con overlay bianco 14% su Window e testo errore su Window. **Non coprono** sistematicamente trasparenze Qt, focus/hover, stati widget o decorazione KWin.

La matematica è un porting contestuale JavaScript→C++; non è un'imposizione di equivalenza bit-per-bit con Java. La dipendenza originale dalla matematica HCT/MCU richiede preservare le relative attribuzioni e licenze nella distribuzione.
