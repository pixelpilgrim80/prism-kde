# Fixture Fase 3C

Prodotte il 2026-11-02 con OpenJDK 27.0.1.0.3 usando `tests/selection_reference.py`. Sono risultati Java host di metodi recuperati con dipendenze controllate, non catture Android/Ruby.

- `selection-input.txt`: 150 casi. Ogni riga contiene `id numero_popolazioni numero_main filter`, poi coppie `ARGB_unsigned popolazione`, poi ARGB della lista main in ordine. Nel runner Java le popolazioni entrano in LinkedHashMap, rendendo esplicita l'iterazione di ingresso; le HashMap intermedie rimangono quelle create dal codice recuperato.
- `selection-host-java.txt`: per ogni caso `id numero_main_calcolati ARGB... numero_seed ARGB...`. MainColors viene calcolato indipendentemente dalla lista main fornita ai seed. Tutti i valori e l'ordine sono confrontati esattamente.
- `cam-host-java.txt`: 2834 record `id ARGB hue_float_bits chroma_float_bits hue_double_bits chroma_double_bits`, interi unsigned decimali. Il test `selection.framework_fixture` richiede uguaglianza bit per bit dei due campi float.
- `cam-differences.txt`: audit senza tolleranze dei record non coincidenti; indice a base zero e righe C++/Java complete. Le differenze double sono OPEN; non sono promosse a PASS intermedio perché gli ARGB finali coincidono.
- `selection-sources.sha256`: identità dei sorgenti recuperati consultati dal runner, percorsi relativi a googlebook-recovery/analysis. La trasformazione temporanea necessaria per compilare un generico raw è dichiarata nel rapporto.

I casi comprendono vuoto, RGB con conteggi noti, all-zero con main duplicati e neutri, alpha distinti sullo stesso RGB (pareggi), soglia 1%, overflow di IntStream.sum a zero e negativo, 100 distribuzioni LCG riproducibili con filtro alternato, bucket HashMap con collisioni e cambi capacità, scale di grigio 8…256, hue sui due lati di 0°, chroma immediatamente sotto/sopra 5, arresto a un seed a 90°, lista main oltre quattro nel ramo zero.

Le soglie matematiche esatte 5, 0.01, 15° e i vicinati 30/31 bin sono inoltre verificati dai test C++ con valori rappresentabili/nextafter. Questi test delle formule non sono presentati come colori RGB che realizzano esattamente un valore di chroma arbitrario.

Rigenerazione esplicita dopo la build fuori repository:

```sh
python3 tests/selection_reference.py \
  --sources /percorso/googlebook-recovery/analysis \
  --executable /tmp/monet-3c-build/color_selection_tests \
  --inputs tests/fixtures/selection-input.txt \
  --fixtures tests/fixtures
```

Gli attesi provengono solo dal Java. Il comando scrive anche tutte le differenze CAM osservate, senza troncare il file; l'output a schermo ne mostra soltanto tre esempi. Gli originali sono letti, gli hash controllati prima/dopo, le classi compilate in una directory temporanea rimossa a fine esecuzione.
