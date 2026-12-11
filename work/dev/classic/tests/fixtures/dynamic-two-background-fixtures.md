# Fixture Java host — due background, R3-C

2026-11-05. **24.984 casi interamente sintetici**: nessuna riga certifica una configurazione raggiungibile del catalogo Ruby o l'esecuzione ART. I metodi getTone originali interi sono compilati con oggetti foglia per i due toni già risolti, pair=null, curva disponibile. Nessuna nuova definizione semantica.

## File e rappresentazione

- `dynamic-two-background-input.txt`: colonne R3-B immutate (`spec dark isBackground fixedDim fgBits firstBgBits contrastBits lowBits normalBits mediumBits highBits`) seguite da `secondBgBits`. I double sono uint64 decimali raw IEEE-754. Spec 0/1/2 = versione effettiva 2021/2025/2026; nessun ordinamento degli input.
- `dynamic-two-background-java.txt`: una traccia di **71 campi** per riga. Primi 38 campi: schema diagnostico R3-B, incluso il tono dopo contrasto/bande sul primo background. Altri 33 campi descritti sotto. I campi booleani e choice sono interi; i double sono pattern uint64, compresi signed zero e sentinel.
- `dynamic-two-background-mismatches.json`: diagnosi indicizzata zero-based, campi divergenti, prima divergenza, input/esponente/output pow, replay downstream su entrambi i runtime, differenze decisionali e toni finali. Non modifica gli attesi Java.
- `dynamic-two-background-sources.sha256`: nuovo manifest dei 26 riferimenti Java/DEX già attestati; byte-identico a quello R3-B. Manifest e fixture precedenti restano invariati.

I 33 campi aggiuntivi, indici relativi a questo suffisso:

| Indici | Significato |
|---|---|
| 0–6 | maxBg, minBg, rapporto max, rapporto min o −1 se non valutato, lighter o −1 se assente, darker o −1 se assente, tono finale originale |
| 7–14 | corrected, minimum_checked, light_valid, dark_valid, first_prefers_light, second_preference_checked, second_prefers_light, choice |
| 15–23 | Diagnosi lighter(max): Y, Y+5, moltiplicazione, Y candidata, input labF, pow, labF, ×116, −16 |
| 24–32 | Stessi campi per darker(min), con divisione |

Choice 0=unchanged, 1=preferred_light, 2=fallback_light (100), 3=sole_light, 4=sole_dark, 5=dark con entrambi validi, 6=fallback_dark (0). Quando corrected=false, i 18 campi diagnostici aggiuntivi sono placeholder +0. Per Y candidata fuori dominio i cinque campi labF sono +0; sul ramo lineare il campo pow è +0. Le condizioni di presenza/validità distinguono un candidato non eseguito dal sentinel reale −1. Le diagnostiche del prefisso calcolano anche dati non usati dal prodotto e non ne cambiano il percorso.

## Corpus

| Gruppo | Righe | Scelta degli input |
|---|---:|---|
| Estensione del corpus R3-B | 7.819 | Ogni riga del generatore R3-B con secondo sfondo a rotazione: identico al primo,0,10,49,59.5,90,100 |
| Griglia a due sfondi | 16.200 | 3 spec × 2 modalità × 25 foreground × 12 coppie ordinate × 3 livelli (−0.5/0/0.5) × 3 rapporti (1/4.5/22) |
| Origini pow nel secondo stadio | 36 | Tre coppie tono/rapporto storiche × spec/mode/isBackground; lighter(max) o darker(min) nel ramo aggiuntivo |
| Soglie di rapporto | 405 | 3 spec × 5 fg × 3 primi bg × 3 secondi bg × rapporto minimo iniziale e nextafter inferiore/superiore |
| Scambio dei background | 12 | 90/80 contro 80/90, contrasto negativo e rapporto 1, tutte spec/mode |
| Pseudocasuali | 512 | `random.Random(0x3E03C)`, tre toni finiti, livelli −2/−0.5/−0/+0/0.5/2.5 e rapporti 0.5…25 |

I 25 foreground comprendono ±0, minimo subnormale positivo,1,49,50,57,59.5,60,65,99,nextafter(100,0),100 e i due vicini di 49/50/57/59.5/60/65. Le coppie comprendono uguali, estremi 0/100 e 100/0, entrambe scure 10/20, entrambe chiare 90/80, 49/65 e 65/49, ±0 invertiti e valori intorno a 59.5. Il gruppo R3-B aggiunge anche curve non monotone e casi isBackground/fixed_dim sintetici.

Copertura del suffisso originale: unchanged 12.650; preferred_light 681; fallback_light 9.077; sole_dark 657; dark con due candidati validi 7; fallback_dark 1.912. Sole_light non raggiunto: implementato, ma non qualificato dinamicamente da questo corpus. Secondo rapporto valutato 14.972 volte, saltato dallo short circuit 10.012 volte. Non è una prova di copertura esaustiva.

Le righe 24460/24461 mostrano esplicitamente che l'ordine conta: bg 90/80 →89.6, 80/90 →79.6 con fg20, livello −0.5, curva1, spec2021; le altre dieci righe ripetono il confronto per mode/spec. Nessuna regola di normalizzazione è inventata.

## Oracolo e diagnosi

Il runner riusa `write_host` Contrast invariato: corpi completi di getTone 2021/2025, dispatch DynamicColor, Contrast, ContrastCurve, labF e Y originali. Verifica l'ereditarietà 2026 come R3-B. Lo scaffold usa contenitori dati, non una ricostruzione del Builder/DynamicScheme o di un grafo generale. I due oggetti background restituiscono toni costanti. La traccia del prefisso viene prima verificata contro la chiamata originale senza secondo sfondo; poi la traccia completa viene verificata nei bit contro una chiamata originale con secondBackground realmente presente. Non si sostituiscono i branch originali con la sola trascrizione diagnostica.

Il confronto preserva i 71 campi, distinguendo double e percorso logico. **24.912 tracce HOST_MATCH; 72 mismatch numerici documentati; zero divergenze decisionali.**

- Righe 6048–6083: 36 origini nel prefisso R3-B, ciascuna riconfermata tramite la sua diagnosi completa. 18 scarti propagano al tono finale; 18 vengono riassorbiti dal ramo seguente.
- Righe 24019–24054: 36 prime divergenze in pow dei nuovi lighter(max)/darker(min), tutti con tono finale diverso. Stessi tre input storici, dimostrati per input e stadi e non dedotti dal conteggio.

Per ciascuna riga differente vengono verificati gli stadi prima di pow, il primo pow causale, labF e aritmetica successiva, validità del candidato, rapporti del controllo a due sfondi, short circuit, preferenze e scelta finale. I replay con i pow effettivamente osservati devono ricostruire sia il risultato C++ sia quello Java. Il registro conserva separatamente campi numerici, eventuali cambi di decisione e cambi del tono finale. Ogni causa non spiegata produce errore OPEN; nessun nuovo mismatch è automaticamente accettato come storico. Il registro stesso deve coincidere con la caratterizzazione conservata, senza epsilon.

`--generate` richiede le fonti e rifiuta di sovrascrivere i nuovi tre artefatti; CTest non lo usa. La fixture Java conserva gli output originali, compresi i 72 scarti; non viene corretta per far passare il C++. I test di caratterizzazione possono riuscire con tali differenze soltanto quando la diagnosi esatta è riprodotta. Gli originali test numerici R3-A rimangono falliti.

```sh
# Offline: caratterizzazione e diagnosi, nessun Java richiesto.
python3 -B tests/dynamic_two_background_reference.py --executable /percorso/dynamic_two_background_tests
# Rivalida anche il Java originale e tutti gli hash esterni prima/dopo.
python3 -B tests/dynamic_two_background_reference.py \
  --sources /home/francesco/Progetti/googlebook-recovery/analysis \
  --executable /percorso/dynamic_two_background_tests
```

Il test offline richiede solo Python già utilizzato nei test del progetto; quello Java è opt-in con MONET_ANDROID_ANALYSIS_DIR. La libreria e i tre test C++ non richiedono questi strumenti. Su altri host un diverso risultato del confronto richiede indagine, non sovrascrittura del registro. Nessuna equivalenza universale delle funzioni matematiche, ART o pixel Android è dichiarata.
