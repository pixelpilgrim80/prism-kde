# Fixture indipendenti dal C++

Generate il 2026-11-02 con `tests/android_reference.py`, OpenJDK 27.0.1.0.3. Il programma Java recuperato è compilato senza modificare i suoi file esterni; gli shim sono descritti nel [rapporto](../../reports/phase-3b.md). Non sono catture runtime Android.

- `wu-host-java.txt`: 33 raster × maxColors {1,2,5,16,128}, 165 righe. Formato `id max numero_seed ARGB_unsigned...`.
- `celebi-host-java.txt`: stessi raster/parametri, 133 righe; esclusi i 32 casi in cui Wu produce zero seed, ramo bloccato esplicitamente nel C++. Formato `id max numero_swatch ARGB_unsigned:popolazione...`.
- `edges-host-java.txt`: 5 istogrammi ordinati, seed espliciti, casi di arresto prima del ricalcolo, centroidi vuoti e alpha. Formato `id numero_swatch ARGB_unsigned:popolazione...`.
- `random-host-java.txt`: 7 bound, 12 estrazioni consecutive per bound da Random(272008), inclusi bound che esercitano rejection sampling. Formato `bound estrazione...`.

I corpus sono descritti separatamente nei due esecutori: uniforme rosso 12544 pixel; tre alpha dello stesso RGB; tre colori con conteggi noti; 27 raster LCG di 39…117 pixel; raster RGB ripetuto di 12544 pixel che esercita overflow Wu; 256 grigi; 2000 chiavi con collisioni. Le definizioni intere degli input coincidono per costruzione, gli output derivano solo dal Java.

Rigenerazione esplicita (nessuna compilazione dentro il repository):

```sh
python3 tests/android_reference.py \
  --sources /percorso/googlebook-recovery/analysis \
  --executable /tmp/monet-3b-build/quantizer_tests \
  --fixtures tests/fixtures
```

L'opzione `--fixtures` salva l'atteso Java, poi verifica il risultato C++; non usa il C++ per creare l'atteso. Il test normale legge soltanto questi file e fallisce su qualsiasi differenza di byte/ordine/conteggio.
