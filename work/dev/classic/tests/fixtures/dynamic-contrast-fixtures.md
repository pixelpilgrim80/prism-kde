# Fixture dynamic contrast — R3-A

`dynamic-contrast-primitives-java.txt`: 14.729 record sintetici, generati dal Java recuperato durante l'avvio R3 e **non rigenerati durante la diagnosi successiva**. SHA-256 invariato `e84e4d71bfca6101c255db1ba686d95029cb8710c75508eeb3b9eefb647bc1d4`.

Formato: `op input1_uint64 input2_uint64 expected_uint64`; ciascun uint64 rappresenta i bit del double. Op0 = Y da tone;1 = ratioOfYs;2 = ratioOfTones;3 = lighter;4 = darker;5 = foregroundTone;6 = preferenza foreground chiaro, resa come double0/1.

Il generatore deterministico è `primitive_corpus()` in `tests/dynamic_contrast_reference.py`, seed0x3E03: estremi0/100 e signed zero, threshold8/50/57/59.5/60/100 con nextafter, ratio<1 e1…21, oltre21 e1000, toni esterni per sentinel, 2.048 combinazioni pseudocasuali e rapporti di soglia derivati dal Java originale. Nessun ruolo del catalogo, schema Light/Dark o contrast level è risolto da queste primitive; tali verifiche restano R3-B e successive. Nessuna osservazione runtime Android.

Il manifest separato `dynamic-contrast-sources.sha256` contiene26 hash di riferimenti consultati o verificati; i manifest precedenti restano invariati. Il runner compila Contrast e ContrastCurve originali, MathUtils, labF/yFromLstar estratti da ColorUtils, outline aritmetico originale, foregroundTone/tonePrefersLightForeground/getTone di DynamicColor. Compila anche getTone2021/2025 completi per rendere disponibile la catena recuperata, ma questo corpus esegue solo le primitive. Contenitori schema/ruoli/enum sono temporanei, nessun solver HCT inverso viene eseguito. Nessuna sostituzione della matematica Java.

**14.723 risultati coincidono nei bit; sei differiscono di un ULP**, indici a base zero4916/4918,8085/8086,12992/12994. I due test esatti continuano a fallire: nessuna whitelist, epsilon, modifica degli attesi o arrotondamento manuale. Questi sei casi non sono i741 scarti intermedi3D, che restano separati.

`tests/dynamic_contrast_diagnosis.py` legge le fixture senza scriverle, verifica gli hash delle fonti, genera probe temporanei Java/C++ e scrive un nuovo JSON al percorso richiesto. Confronta i passaggi intermedi, verifica che la prima divergenza sia pow e che il solo valore pow Java riproduca il risultato finale negli esperimenti diagnostici. La sostituzione non entra nella libreria o nei test. Verifica inoltre le costanti, FE_TONEAREST, i flag di compilazione e l'assenza di istruzioni FMA nei due oggetti esaminati. I bytecode locali Math.pow/StrictMath.pow e gli esperimenti−Xint/DisableIntrinsic sono registrati per distinguere il comportamento della JVM dal C++.

Traccia completa in [phase-3e-r3a-numeric-trace.json](../../reports/phase-3e-r3a-numeric-trace.json); sintesi in [report R3](../../reports/phase-3e-r3.md). Non cambia il profilo numerico3D e non costituisce un'implementazione di pow compatibile JVM.
