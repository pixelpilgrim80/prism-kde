# Fixture del resolver con un background — R3-B

2026-11-05. **Tutti i 7.819 casi sono sintetici.** Nessuna riga viene classificata come configurazione raggiungibile nel catalogo Ruby. Le definizioni del catalogo sono esaminate per i confini, non utilizzate per sostituire le lambda dei ruoli con valori assunti.

## Artefatti e formato

- `dynamic-background-input.txt`: 7.819 righe; `spec dark isBackground fixedDim fgBits bgBits contrastBits lowBits normalBits mediumBits highBits`. Spec 0/1/2 = effettiva 2021/2025/2026; flag 0/1. I sette valori numerici sono uint64 decimali dei pattern binary64, non decimali riconvertiti.
- `dynamic-background-java.txt`: 7.819 tracce Java originali, 38 campi per riga. Le prime cinque colonne sono target, rapporto iniziale, tono dopo contrasto, rapporto della banda o −1 se assente, tono finale. Seguono quattro booleani: insufficiente, negativo, aggiustato, banda applicata. Seguono per lighter e darker nove valori ciascuno: Y, Y+5, moltiplicazione/divisione, Y candidata, input labF, pow, labF, ×116, −16. Seguono lighter, darker, rapporto chiaro, rapporto scuro, foregroundTone; infine sei booleani: chiaro invalido, scuro invalido, preferenza chiara, differenza trascurabile, scelta chiara, banda superiore. I 28 double sono pattern raw uint64; i dieci booleani sono 0/1.
- `dynamic-background-mismatches.json`: diagnosi per indice zero-based di ciascuna traccia differente, valori finali C++ e Java, primo pow causale, input/esponente/output raw, campi diversi, confronto decisioni e replay downstream. Non sostituisce alcun atteso Java.
- `dynamic-background-sources.sha256`: 26 riferimenti Java/DEX, fissati tramite hash. È un nuovo manifest che conserva il contenuto del manifest Contrast R3-A, senza modificarlo.

Per Y candidata fuori [0,100], i cinque campi input/pow/lab/times/minus sono placeholder +0 perché il percorso non esegue labF. Per input labF nel ramo lineare, il campo pow è +0, non un'esecuzione inventata. Lighter/darker originali e relativi flag conservano i sentinel e le condizioni effettive. Le tracce calcolano anche candidati non usati dal resolver, soltanto per la diagnosi: non sono nuove operazioni nel prodotto.

## Composizione deterministica

| Gruppo | Righe | Perimetro |
|---|---:|---|
| Griglia | 5.832 | 3 spec × 2 modalità × 2 isBackground × 18 toni fg × 3 bg (0/50/100) × 3 livelli (−0.5/0/0.5) × 3 rapporti (1/4.5/22) |
| Suffisso fixed_dim | 216 | 3 spec × 2 modalità × 2 isBackground × 18 toni, bg=0, rapporto=1 |
| Tre input storici | 36 | 3 spec × 2 modalità × 2 isBackground × 3 coppie tono/rapporto R3-A, fg=bg |
| Pseudocasuali | 1.024 | `random.Random(0x3E03B)`, toni uniformi [0,100], curve anche non monotone, livelli inclusi −2 e 2.5 e vicini di zero |
| Toni coincidenti e nodi curva | 486 | 3 spec × 18 toni fg=bg × 9 livelli ai nodi/vicini; curva (1,3,7,4.5) |
| Rapporti di soglia | 225 | 3 spec × 5 fg × 5 bg × rapporto iniziale e nextafter inferiore/superiore |

I 18 toni comprendono −0/+0,49,50,57,60,65,100 e i vicini inferiori/superiori di 49/50/57/60/65. Sono coperti contrasto sufficiente/insufficiente, richiesta non raggiungibile (22), estremi chiari/scuri/intermedi, banda 2021 e clamp 2025/2026. I rapporti di soglia sono costruiti con la stessa aritmetica ordinata di Y/rapporto (senza pow) e confrontati col Java originale. Nessun epsilon.

Le definizioni `primaryFixedDim`, `secondaryFixedDim`, `tertiaryFixedDim` dei tre ColorSpec consultati assegnano ToneDeltaPair: quei ruoli reali non rientrano nel resolver R3-B. I 216 casi del suffisso testano esclusivamente il ramo sintetico senza coppia, non rimuovono relazioni da ruoli del catalogo.

## Oracolo, differenziale e classificazione

Il runner riusa `write_host` di `dynamic_contrast_reference.py` senza modificarlo: estrae integralmente i getTone originali 2021/2025 e DynamicColor.getTone, foregroundTone, le primitive Contrast e ContrastCurve. La classe 2026 del harness eredita 2025 solo dopo aver verificato la stessa ereditarietà e assenza di override nella fonte recuperata. Le classi di supporto contengono i dati necessari a compilare anche i rami esclusi; pair/secondBackground sono realmente null. Il background è un oggetto foglia con tono numerico costante e nessun altro background. DynamicScheme è un contenitore dei dati effettivi già selezionati; il suo costruttore originale/downgrade non viene simulato come ulteriore verifica.

La traccia diagnostica parallela viene confrontata nei bit col tono del **metodo originale intero** su ogni riga Java: non diventa un oracolo alternativo. Gli hash esterni sono verificati prima e dopo il replay; nessun sorgente recuperato viene scritto.

7.783 righe sono `HOST_MATCH` su tutti i 38 campi. Le righe 6048–6083 contengono i 36 mismatch numerici documentati (tre input replicati sulle 12 combinazioni spec/mode/isBackground), tutti con tono finale differente. Per ogni riga il runner verifica uguaglianza degli stadi prima di pow, prima divergenza nel pow appropriato e ricostruzione delle operazioni dopo il pow osservato per **entrambi** i runtime. Verifica anche tutti i booleani, inclusi selezione lighter/darker e ramo di banda. Zero divergenze decisionali. Non è parità bit per bit dell'intero corpus.

Il test termina con successo soltanto se corpus, tracce Java, diagnosi e registro dei mismatch restano identici alla caratterizzazione conservata. Un nuovo scarto, una diversa decisione o una causa non spiegata produce errore; non viene assorbito da una tolleranza o automaticamente attribuito ai sei casi storici. `--generate` richiede le fonti Java e rifiuta di sovrascrivere i tre nuovi artefatti già presenti; non è invocato da CTest. Non rigenera alcuna fixture precedente.

```sh
# Replay offline: nessun Java o percorso esterno necessario.
python3 -B tests/dynamic_background_reference.py --executable /percorso/dynamic_background_tests
# Rivalida anche il Java originale e gli hash.
python3 -B tests/dynamic_background_reference.py \
  --sources /home/francesco/Progetti/googlebook-recovery/analysis \
  --executable /percorso/dynamic_background_tests
```

Il CTest offline è registrato se Python è disponibile; quello Java è abilitato solo dall'opzione esistente `MONET_ANDROID_ANALYSIS_DIR`. La libreria e i tre test C++ non richiedono Python/Java. Su altro host il registro delle differenze può non coincidere: è un errore da indagare, non autorizza a sovrascriverlo. Nessuna prova runtime ART o generazione di pixel Android.
