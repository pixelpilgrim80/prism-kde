# Fixture Fase 3D

Generate il 2026-11-02 con `tests/palette_reference.py`, OpenJDK 27.0.1.0.3. Il riferimento usa ricette e helper Java recuperati, **ma un solver HCT inverso ricostruito localmente** da v18.26. Non è un'esecuzione dell'originale Android/Googlebook né del metodo raw Hct.from, che non compila correttamente dal decompilato disponibile.

`palettes-input.txt` contiene 923 righe con identificatori unici:

- `H id hue chroma tone`: 364 conversioni HCT inverse, estremi, neutri, chroma fino a 200, hue negative/multiple e vicine a limiti giallo/blu.
- `T id hue chroma`: 55 palette isolate, inclusi 104.999/105/124.999/125 per T99.
- `P id seed variant requested_spec platform dark contrast seed_policy`: 504 configurazioni. Gli enum corrispondono all'ordine dichiarato nell'API; 480 combinazioni di 10 seed×8 varianti×3 spec×2 modalità, più 24 casi piattaforma/contrasto/policy Ruby.

Gli attesi `palettes-host-java.txt` derivano esclusivamente dal runner Java:

- H: `H id ARGB hue_bits chroma_bits tone_bits`.
- T: `T id` seguito dal blocco palette.
- P: `P id effective_spec effective_seed` seguito dai sei blocchi primary, secondary, tertiary, neutral, neutralVariant, error.
- Ogni blocco palette ha 18 interi unsigned: bit double hue, bit double chroma, ARGB key, poi ARGB per i tone `{0,1,10,20,30,40,50,60,70,80,90,95,98,99,100}`.

Confronto esatto di tutti gli ARGB/key/spec, senza tolleranze. Gli intermediate double sono confrontati nei bit e ogni differenza è registrata separatamente in `palettes-numeric-differences.txt`: tuple `(indice_riga_zero_based, indice_token_zero_based, C++, Java)`. Il file `palettes-argb-differences.txt` è vuoto nella consegna, perché nessun ARGB/key/spec differisce.

Il PASS CTest delle fixture certifica i campi ARGB/key/spec; i double diversi rimangono OPEN. Non si interpreta il codice di uscita del runner che ha prodotto l'audit come prova di uguaglianza dei double. Il manifest `palettes-sources.sha256` identifica i riferimenti recuperati e il solver host ricostruito usati, con percorsi relativi a googlebook-recovery/analysis.

Rigenerazione esplicita:

```sh
python3 tests/palette_reference.py \
  --sources /percorso/googlebook-recovery/analysis \
  --executable /tmp/monet-3d-build/palette_tests \
  --inputs tests/fixtures/palettes-input.txt \
  --fixtures tests/fixtures
```

Content e CMF non sono fixture saltate fingendo un PASS: sono rami non supportati, verificati separatamente tramite eccezioni in tutte e tre le specifiche richieste. Il runner non ripara la selezione analogous di Content. Le classi Java vengono costruite solo in una directory `/tmp` rimossa a fine esecuzione; nessun sorgente originale è scritto nel repository.
