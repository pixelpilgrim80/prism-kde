# Evidenze del protocollo R3-E2c

Il nuovo adattatore `tests/dynamic_role_traversal_reference.py` legge le tracce E1 immutate e verifica la nuova proiezione contro comparison.json. Non esegue callback né usa il grafo per generare richieste. Sorgenti originali e harness E1 restano in sola lettura. Il replay Java integrale delle88 tracce è separato ed è registrato nel preflight.

## Proiezione dimostrabile

| Famiglia per spec2021/2025/2026 | Casi | Ingressi getTone osservabili |
|---|---:|---:|
|leaf_repeat|3|6|
|single|3|6|
|two|3|12|
|curve_absent|3|3|
|missing_tone|3|3|
|Totale|15|30|

OrderHarness E1 righe10–17/20–25/37: role installa una callback pair:null che viene applicata una volta all'ingresso dei getTone originali S03/S04; i casi selezionati non invocano quella Function direttamente e non installano un pair non null. Le istanze r (a per missing_tone), b e c sono esplicite e univoche nel singolo caso. Il mapping C++ è locale a quel caso: r/a→chiave1, b→2,c→3, con nomi diagnostici esclusi dall'identità. r e a non coesistono come due oggetti nel caso selezionato. Nessuna fusione per nome di un catalogo generale.

Il contesto C++ porta la spec effettiva della traccia; la stessa istanza di schema viene conservata per le richieste del caso. Il marker pair:null nel root dimostra l'ingresso, quello b/c dimostra una chiamata getTone del relativo sfondo; i guard e la costruzione controllata identificano il parent r. In two, b viene richiesto due volte e c una volta. In curve_absent, esiste/seleziona il riferimento b ma nessun b.pair:null: viene importata soltanto la richiesta radice.

Il parent è attestato per queste sole foglie controllate dai corpi originali e dall'harness, non inferito dal semplice ordine di nomi nella traccia. Entrate e rapporti sono serializzati con coordinate event:N. Ogni ID one-based è locale alla sessione C++ e non viene attribuito al Java.

## Raccordi espliciti e status

Le tracce E1 non contengono eventi completi di uscita. Per mantenere lo stack del protocollo si inseriscono27 comandi complete marcati **DESIGN_CHOICE**, `bridge:return-not-logged`. Non sono eventi Java ricostruiti o tempi di ritorno osservati. Il C++ non calcola risultati per chiuderli. comparison.json distingue observed_entries e design_return_bridges; l'output del replay distingue REFERENCE_MATCH entry e DESIGN_CHOICE complete/fail.

Le3 prove missing_tone terminano con status NULL_POINTER osservato. Si registra esplicitamente fail della radice con motivo observed:NULL_POINTER: lo status è del riferimento, la macchina a stati C++ e l'associazione dell'eccezione al fallimento sono DESIGN_CHOICE. Nessuna eccezione Java viene generata dal protocollo. La conversione è conservata nel JSON e nel confronto, non presentata come un evento originale aggiuntivo.

Le73 tracce E1 non proiettate sono enumerate UNVERIFIED. Fra esse ci sono5 HARNESS_LIMIT esterni: nessuna conversione automatica in una politica C++ per cicli. Alias base/tone, cache/ARGB e istanze omonime richiederebbero una ricostruzione più ampia di identità e chiamate, non svolta qui. Le identità omonime sono comunque distinte nei nuovi test strutturali e nella prova Java E2a precedente rieseguita dalla suite.

**Risultato:**15 casi REFERENCE_MATCH limitato/30 ingressi;8 categorie DESIGN_CHOICE;73 casi E1 UNVERIFIED nel nuovo replay;0 MISMATCH. Nessuna corrispondenza cromatica dichiarata. La presenza di raccordi dichiarati non rende verificata l'intera sequenza di ritorni Java.

## Riproduzione e copertura

```sh
python3 -B tests/dynamic_role_traversal_reference.py \
  --executable /percorso/build/dynamic_role_traversal_tests
```

Il runner confronta digest E1, proiezione integrale e output esatto del C++. Non dispone di --capture per sovrascrivere vecchie evidenze. L'eseguibile riceve dichiarazioni di grafo separate dai comandi root/child/complete/fail. Le dichiarazioni descrivono solo i campi espliciti dei casi scelti e non generano ingressi. I completamenti e fallimenti sono comandi espliciti dell'adattatore.

20 modalità unitarie: empty,root,child,chain,siblings,repeated,names,contexts,unrequested,undeclared,unknown,closed_parent,double_complete,failure,self,cycle,untraversed_cycle,order,invalid,snapshot. Coprono tutti i18 casi richiesti e aggiungono matrice degli errori e isolamento dello snapshot. Una ricorrenza attiva viene accettata e annotata; il test invia una sequenza finita di tre richieste, senza un motore ricorsivo. I rifiuti cambiano solo la traccia diagnostica, non richieste/stati/percorso. La stessa identità terminata può essere richiesta nuovamente, con ID distinto e nessun riuso del risultato.

sources.sha256 conserva26 sorgenti Java/DEX del riferimento recuperato. L'indice E1 S01–S24 collega coordinate e digest. validation.json conserva esecuzioni, conteggi, link e hash dei log. integrity.json include snapshot iniziale, unica modifica CMake e nuovi file, escludendo l'autoreferenza del registro. Nessuna fixture o API storica modificata; nessuna nuova esecuzione ART.
