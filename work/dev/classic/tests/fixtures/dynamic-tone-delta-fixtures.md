# Fixture ToneDeltaPair con contrasto — R3-D

2026-11-05. **9.668 casi sintetici**, ciascuno con due richieste indipendenti A e B. Le ancore2025/2026 sono fornite, non risolte simultaneamente. Nessuna raggiungibilità del catalogo Ruby o esecuzione ART è dichiarata.

## Formato e artefatti

- `dynamic-tone-delta-input.txt`:14 interi seguiti da16 uint64 raw binary64.
- `dynamic-tone-delta-java.txt`:198 campi di traccia per riga:99 per richiesta, nell'ordine A poi B.
- `dynamic-tone-delta-mismatches.json`: diagnosi di ogni caso differente, anche quando entrambi gli output coincidono; input completi nel file parallelo indicizzato zero-based.
- `dynamic-tone-delta-sources.sha256`:26 riferimenti Java/DEX, nuovo file byte-identico al manifest R3-C. Nessun manifest o fixture precedente modificato.

Interi di ingresso: `spec dark polarity constraint stay swapNames fixedA fixedB hasBgA hasBgB hasCurveA hasCurveB isBackgroundA isBackgroundB`. Spec0/1/2=effettiva2021/2025/2026; polarity0…5=DARKER,LIGHTER,RELATIVE_DARKER,RELATIVE_LIGHTER,NEARER,FARTHER; constraint0/1/2=EXACT,NEARER,FARTHER. Swap scambia i nomi a/b delle posizioni, senza ordinare gli oggetti. Fixed aggiunge il suffisso esatto `_fixed_dim`.

Double di ingresso: `delta baseA baseB resolvedA resolvedB contrast bgA bgB lowA normalA mediumA highA lowB normalB mediumB highB`. I flag di presenza governano background/curve; placeholder0/curve1 per dati assenti non vengono usati nel calcolo. Le ancore sono presenti nelle fixture, pur essendo ignorate nel2021; l'API ne permette l'assenza per2021 e testa separatamente il rifiuto della mancanza per2025.

Per ciascuna richiesta, i primi23 campi sono:

| Indici relativi | Significato |
|---|---|
| 0–7 | step, pairA, pairB, contrastA, contrastB, finalA, finalB, tono richiesto |
| 8–11 | targetA,targetB,ratioA,ratioB;−1 se assenti |
| 12–22 | nearerA,contrastApplied,insufficientA,insufficientB,forced,adjustedA,adjustedB,separatedFarther,separatedNearer,band,constraintBranch |

I primi12 sono pattern binary64, gli altri11 flag/codici interi. Seguono due sonde da38 campi nel formato già documentato R3-B, una per ciascun ruolo che ha realmente eseguito foregroundTone; altrimenti38 placeholder zero. La sonda conserva lighter/darker, input/output pow, labF e decisioni interne. Non introduce chiamate ulteriori nel prodotto e non viene generata per una correzione non eseguita. In totale:136 double e62 flag/codici per caso. I prefissi pair/contrast hanno l'ordine versionato documentato nell'API.

## Corpus deterministico

| Gruppo | Casi | Copertura |
|---|---:|---|
| Griglia | 3.240 | 3 spec×2 mode×6 polarity×3 constraint×2 stay×3 delta(−10/0/10)×5 coppie(0/100,100/0,55/55,49/60,60/49) |
| Bande e limiti dei toni | 4.104 | Spec/mode/polarity/constraint/stay, A80 e19 valori B inclusi signed zero,minimo subnormale,49/50/57/60/65/100 e nextafter delle soglie |
| Delta estremi senza background | 648 | −1000/−100/−0/+0/100/1000, tutte spec/mode/polarity/constraint; clamp invertiti e risultati post-banda esterni |
| Tre origini pow con contrasto | 72 | Tre coppie storiche tono/ratio, tutte spec/mode/stay, delta0/10; ancore2025 scelte per far arrivare il tono atteso al contrasto |
| Scarti riassorbiti | 12 |2021, delta1000, entrambe le modalità/stay, tre origini pow; finali clippati senza cancellare la differenza intermedia |
| Confini del delta | 1.080 | nextafter ai due lati dello zero,−0/+0,10 e vicini,100 e vicini; tutte spec/mode/polarity/constraint |
| Pseudocasuali | 512 | Seed `0x3E03D`, delta−10…10, basi0…100, ancore20…80, background indipendenti, curve non monotone, livelli−2/−0.5/−0/+0/0.5/2.5 |

La griglia alterna presenza/assenza dei background e delle curve, curve1/4.5/22, contrasto negativo/zero/positivo, isBackground e suffissi. I delta estremi sono caratterizzati senza contrasto; il caso con tono dopo vincolo fuori dominio e contrasto attivo è un test esplicito di UnsupportedToneDelta, non un caso Java ignorato o normalizzato. Costruttori e prova DEX R2 non vengono rigenerati: già certificati e conservati.

Copertura osservata, contata sulle19.336 richieste: contrasto applicato3.814 volte, saltato15.522; separazione farther2.958, aggiustamento nearer803. Banda2021 nearer1.693, farther/stay162, farther solo178. Clamp2025 basso8.775, alto900. Constraint2025: EXACT4.350, NEARER positivo883/non positivo3.379, FARTHER positivo883/non positivo3.379. Tutti i codici di banda e constraint implementati sono esercitati; non è copertura di ogni arco/input binary64.

Casi per spec:2021=3.231,2025=3.219,2026=3.218. Casi per polarity0…5:1.579,1.605,1.587,1.606,1.690,1.601. StayTogether è testato sia true sia false anche quando l'originale2025 non lo legge. Le posizioni dei ruoli e i nomi sono invertiti nei dati; nessun riordinamento del backend.

## Oracolo e classificazione

Il runner riusa la costruzione host Contrast esistente per compilare integralmente i getTone originali, dispatch, primitive e curve. Assegna i dati del modello ToneDeltaPair senza riscrivere il resolver originale. Per2021 i due ruoli conservano basi/curve e la richiesta usa il proprio background. Per2025 il membro richiesto conserva il ramo pair originale, mentre l'altro è un oggetto foglia che restituisce esattamente l'ancora fornita: non ha un altro background, curva o coppia da applicare di nuovo. Vengono creati due esperimenti separati; l'output A non viene usato come ancora di B.

Le tracce parallele devono produrre lo stesso tono raw delle chiamate originali complete per ogni richiesta. Una callback secondBackground che lancia AssertionError è installata sul richiesto: tutti i casi confermano che il ramo coppia non la consulta. Il test non ricostruisce Builder, catalogo o DynamicScheme completi; il DEX è hash-verificato, non rieseguito.

**9.584 tracce interamente HOST_MATCH;84 casi numericamente differenti, zero divergenze decisionali.** Indici7992–8075:72 casi delle origini pow e12 espliciti riassorbiti. Tono A diverso in68 casi e tono B diverso negli stessi68;16 casi hanno entrambi i toni uguali ma restano mismatch numerici, non HOST_MATCH.

Ogni causa viene verificata dalla sonda: stessi valori prima di pow, prima divergenza pow, replay labF/aritmetica/rapporti e scelta foreground. Poi un replay indipendente del ramo pair usa i valori intermedi osservati separatamente in C++ e Java e deve ricostruire entrambi i prefissi numerici, tutti i flag e gli output. Soltanto dopo si attesta che le origini coincidono con i tre input storici. Nessun nuovo scarto è automaticamente attribuito ai sei mismatch R3-A.

Un cambiamento della caratterizzazione, un valore pre-pow diverso, una causa non spiegata o un replay inconsistente fallisce. CTest non genera dati. `--generate` richiede Java/fonti e rifiuta di sovrascrivere i nuovi artefatti; gli attesi restano quelli Java, senza epsilon. I test originali R3-A sono ancora falliti.

```sh
python3 -B tests/dynamic_tone_delta_reference.py --executable /percorso/dynamic_tone_delta_tests
python3 -B tests/dynamic_tone_delta_reference.py \
  --sources /home/francesco/Progetti/googlebook-recovery/analysis \
  --executable /percorso/dynamic_tone_delta_tests
```

Offline usa Python senza Java; il confronto originale richiede l'opzione test `MONET_ANDROID_ANALYSIS_DIR`. Nessuna dipendenza della libreria. Cambiamenti su altri host richiedono indagine, non sovrascrittura del registro. Stato complessivo PARTIAL per differenze numeriche e perimetro senza grafo/ART.
