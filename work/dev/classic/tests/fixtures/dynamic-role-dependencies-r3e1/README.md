# R3-E1 — prove documentali dell'ordine di risoluzione

2026-11-05. **88 scenari sintetici, non fixture cromatiche del catalogo Ruby.** Nessun file dei checkpoint precedenti viene modificato. Il runner costruisce/compila/esegue il Java soltanto in una TemporaryDirectory sotto `/tmp`, con timeout30 secondi per processo; nessuna JVM è introdotta nel motore.

## Artefatti

| File | Contenuto |
|---|---|
| `OrderHarness.java` | Callback di proprietà con log, ruoli minimi e scenari controllati |
| `replay.py` | Estrazione dei metodi originali, compilazione temporanea, assert su ordine/conteggi e confronto con la cattura |
| `sources.sha256` |26 fonti esterne consultate/compilate o identificate, inclusi DEX e helper di errore |
| `source-index.json` | Mapping S01–S24 a percorso/hash; coordinate e digest dei metodi principali |
| `traces.json` |88 record con ID, esito, risultato e lista ordinata di eventi; limiti e modalità di esecuzione |
| `integrity.json` | Snapshot iniziale E1 e attestazione finale dei file precedenti, fonti e test |

In `traces.json`, result è un uint64 raw per il tono, due valori separati da `:` per alcune chiamate ripetute, un intero ARGB per i test di ordine getArgb, oppure un nome/risultato descrittivo nei test delle factory. Non è un confronto numerico C++/Java. Gli eventi riportano solo ciò che è strumentato: callback, campionamento stub e osservazioni della cache, non ogni istruzione interna al resolver.

## Cosa viene eseguito senza riscrittura dell'algoritmo

I corpi completi recuperati di getTone2021/2025, DynamicColor.getTone/getArgb, getHct2021/2025, Contrast/ContrastCurve e gli helper numerici necessari. Il2026 eredita getTone/getHct2025; le sue factory nel test sono foglie strumentate, **non il catalogo originale**.

Sono inoltre compilati il wrapper di proprietà per extendSpecVersion S08 e il tone di default S09 originali. Della lambda2026 S15 viene compilato il corpo apply originale, con costruttore dati recuperato sinteticamente per il classId e factory/foglie strumentate: case12 (selettore Fixed/Dim) e case22 (pair PHONE/null WATCH). I costruttori ToneDeltaPair necessari sono estratti per compilare tali callback, senza rigenerare le fixture o la prova DEX R2.

**Stub dichiarati:** DynamicScheme è un contenitore di spec effettiva/contrasto/mode/platform senza equals/hashCode; nessun test esegue il costruttore originale o from (lo stub from lancia se chiamato). Hct/TonalPalette restituiscono un ARGB costante e registrano la chiamata: la prova riguarda ordine/cache, non accuratezza HCT, palette o il ramo tone99/yellow. La numerica del contrasto proviene invece dai metodi recuperati. Builder è un contenitore dati per eseguire il wrapper S08: build/extendSpecVersion completi sono analizzati staticamente ma non riprodotti con tutte le dipendenze Android.

S13 usa il nome decompilato `f121platform`, altre fonti `platform`: il runner non rinomina e non assembla tutto il catalogo. Quel file è un'evidenza statica separata. MaterialDynamicColors, Supplier, DynamicScheme originale e altre lambda sono identificati nel manifest per l'analisi; non tutti vengono compilati come classi complete.

## Scenari e principali osservazioni

Le seguenti28 famiglie sono eseguite per spec0/1/2 (2021/2025/2026), per84 scenari:

| Famiglie | Osservazione verificata |
|---|---|
| leaf_repeat | Due getTone sullo stesso oggetto/schema rivalutano pair/tone |
| single / two |2 selezioni del primo sfondo; con il secondo3 selezioni B1,2 B2 e2 risoluzioni B1 |
| background_null / curve_null / curve_absent / second_null | Guard e early return diversi; nessun valore sostitutivo inventato |
| selector_light / selector_dark / changing_selector | Dipendenza condizionale e applicazioni ripetute; un selettore volutamente variabile restituisce A/B/C su tre accessi |
| base_tone_alias / resolved_tone_alias | tone.apply dell'altro non passa dal suo pair/background; getTone propaga le dipendenze |
| pair / pair_background_null / pair_missing_curve |2021 legge le due basi;2025/2026 risolvono il peer prima del proprio background; curve applicate anche dopo un background restituito null nei branch pair pertinenti |
| mutual_pair_bounded_cycle / self_tone_bounded_cycle | Metadati reciproci2021 terminano; peer reciproci2025/2026 e self-tone ripetono fino al guard esterno |
| missing_tone | Oggetto manualmente incompleto produce NullPointerException; non è una definizione normale del Builder |
| default_tone / default_tone_null_background | Wrapper S09 seleziona più volte e può risolvere B1 prima del resolver;4 accessi B1 con valore,2 se null |
| version_tone / version_null_pair / version_chroma_default | S08 sceglie per spec>=2025, null sovrascrive senza fallback, chroma assente vale1 |
| argb_cache_hit / argb_cache_identity / argb_cache_threshold | Hit per stessa istanza dello schema, miss con nuova identità; soglia size>4 verificata prima dell'inserimento dopo il calcolo HCT |
| argb_distinct_role_objects / argb_chroma_multiplier | Cache distinte per oggetti con stesso nome; getHct2021 ignora il multiplier,2025/2026 lo leggono nel ramo campionato |

Quattro ulteriori scenari eseguono la lambda S15 originale su factory foglia: due valori Fixed57/nextUp(57), e piattaforme PHONE/WATCH per il pair primary. Sono prove dei selettori originali, non esecuzioni di ruoli reali completi.

Esiti complessivi:80 OK,5 HARNESS_LIMIT,3 NULL_POINTER attesi. Le liste di eventi e i risultati coincidono fra due processi Java normali e uno con `-Xint` per ciascuna esecuzione del runner. Le assert derivate dal codice controllano conteggi e precedenze; il replay confronta inoltre l'intera cattura.

Il budget normale è160 eventi; per ogni scenario con potenziale ciclo è24. La funzione log controlla il budget **prima** di aggiungere l'evento e solleva un'eccezione propria dell'harness: nessuna ricorsione infinita, StackOverflow o interpretazione di questo limite come meccanismo Ruby. Non sono cercati cicli nel catalogo completo. Il timeout è un ulteriore limite esterno.

## Riproduzione e limiti

```sh
python3 -B tests/fixtures/dynamic-role-dependencies-r3e1/replay.py \
  --sources /home/francesco/Progetti/googlebook-recovery/analysis
```

Il comando verifica le fonti prima/dopo e confronta record e indice conservati. `--capture` è soltanto per una prima cattura e rifiuta di sovrascrivere gli artefatti E1 esistenti; non viene usato dai test CMake. Nessuna fixture precedente viene rigenerata. La costruzione temporanea non modifica gli originali e non installa strumenti.

Non sono verificati ART, intero catalogo/Builder, numerica HCT, tutti i cache layer delle palette/consumatori, comportamento concorrente o purezza generale delle Function. Le callback con contatori sono strumenti sintetici per osservare il metodo, non attribuzioni al catalogo. Gli88 scenari non sono una certificazione numerica né un nuovo conteggio HOST_MATCH del motore. [Grafo documentale](../../../specs/dynamic-role-dependency-graph.md), [contratto proposto](../../../specs/dynamic-role-resolution-contract.md), [rapporto](../../../reports/phase-3e-r3e1.md).
