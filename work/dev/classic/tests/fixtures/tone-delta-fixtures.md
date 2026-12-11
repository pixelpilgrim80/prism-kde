# Fixture ToneDeltaPair 3E-R2

Tutti i 9.050 record sono **sintetici**, non catture Android e non fixture dei ruoli Ruby completi. Gli attesi di `tone-delta-host-java.txt` provengono dal Java host, prima del confronto C++. Nessun epsilon: output confrontati nei 64 bit.

Formato di ogni riga, interi decimali separati da spazio:

```text
spec dark polarity constraint stay delta_bits tone_a_bits tone_b_bits other_bits contrast_bits requested_a is_background fixed_suffix expected_bits
```

Spec 0/1/2 = 2021/2025/2026. Polarity 0…5 = DARKER/LIGHTER/RELATIVE_DARKER/RELATIVE_LIGHTER/NEARER/FARTHER. Constraint 0/1/2 = EXACT/NEARER/FARTHER. Booleani 0/1. Tutti i campi `_bits` sono rappresentazioni uint64 dei double IEEE754. `fixed_suffix` aggiunge `_fixed_dim` al nome del solo membro richiesto. Background/secondBackground/curve assenti per entrambi i ruoli.

Il generatore deterministico è `corpus()` in `tests/tone_delta_reference.py`: matrice principale di 6.480 record, 504 record alle soglie, 2.048 pseudocasuali con seed0x3E02 e 18 casi estremi con contrasto−1/0/1. Include Light/Dark, tutte le polarità e constraint, delta−10/−0/+0/5/10, estremi±100/±1000, toni coincidenti0/50/55/100, nextafter intorno a50/57/60, toni49/60/65, stato background e suffisso. Il contrasto è inerte in assenza di background: i relativi test dimostrano solo questo ramo. In 2025 l'altro tono già risolto è una costante indipendente dal suo tono base nei casi pseudocasuali.

122 output sono esterni a0…100 sugli input sintetici estremi: non eliminati e non promossi a uso cromatico valido. Sui 2.160 casi corrispondenti della matrice principale, 1.305 risultati differiscono fra2021 e2025; zero fra2025 e2026.

## Java host

Manifest separato `tone-delta-sources.sha256`, 26 file esterni, controllato prima e dopo. I due manifest storici non vengono scritti. Il harness temporaneo in `/tmp` estrae **interamente** i due getTone da ColorSpec2021/2025, getTone di DynamicColor, i due costruttori di ToneDeltaPair e compila MathUtils/ContrastCurve originali. Nessuna riparazione del getTone2021 è necessaria per questo replay.

Enum ricostruite dagli ordinali; DynamicScheme e DynamicColor sono contenitori minimi di dati. ColorSpecs è il dispatch recuperato. ColorSpec2026 temporaneo eredita2025 dopo controllo dell'assenza di override nel sorgente recuperato. I metodi Contrast e foregroundTone sono stub che **sollevano AssertionError** se chiamati: nessun algoritmo sostitutivo del contrasto viene introdotto. Nel2025 l'altro ruolo è senza pair/background e restituisce il valore già risolto fornito; nessuna ricorsione ciclica viene emulata.

Un costruttore aggiuntivo nel solo contenitore temporaneo permette di fornire combinazioni arbitrarie di stayTogether/delta/constraint per le prove sintetiche. I due costruttori originali vengono comunque eseguiti e controllati a ogni record; nessuna reflection o modifica dei riferimenti esterni. Il generatore scrive soltanto nuovi file R2 e rifiuta di sovrascrivere gli attesi; la modalità ordinaria non scrive fixture.

## Bytecode

`tone-delta-dex.json` contiene hash del DEX, offset code_item3630520, 37 registri, 621 code unit, hash delle istruzioni dell'intero getTone2021 e le code unit0x33…0x46 della decisione di polarità. `tests/tone_delta_dex.py` legge tabelle DEX e class_data senza librerie esterne, risolve i nomi dei tre field e interpreta soltanto quella sequenza di branch per le sei polarità e Light/Dark. Non è un esecutore completo Dalvik.

```text
0033 sget-object v10, NEARER
0035 if-eq v9, v10, 0046
0037 sget-object v10, LIGHTER
0039 if-ne v9, v10, 003d
003b if-eqz v4, 0046
003d sget-object v10, DARKER
003f if-ne v9, v10, 0044
0041 if-nez v4, 0044
0043 goto 0046
0044 const/4 v9, 0
0045 goto 0047
0046 const/4 v9, 1
```

v4 è isDark; v9 entra come polarity e all'uscita indica roleA nearer. Entrambi LIGHTER e DARKER portano a true in Light e false in Dark. La vista fallback jadx1.5.6 è stata generata in `/tmp` per leggere anche il resto del ramo; il controllo decisivo archiviato legge direttamente i byte DEX.

Raggiungibilità statica distinta: `ColorSpec2021$$ExternalSyntheticLambda11`, case0, associa primaryFixed/primaryFixedDim con LIGHTER, delta10 e stayTogether true; case3 associa tertiaryContainer/tertiary con NEARER e stayTogether false. `ColorSpec2025$$ExternalSyntheticLambda1`, case22, associa primaryFixedDim/primaryFixed con DARKER/delta5/EXACT; case24, solo PHONE, associa primaryContainer/primary con RELATIVE_LIGHTER/delta5/FARTHER. Questi sono collegamenti confermati, **non ruoli implementati qui**. Non si sostiene che l'assenza del background del corpus o delta negativi/nulli siano raggiungibili da tali ruoli; catalogo, curve e condizioni delle lambda restano fuori dal replay.
