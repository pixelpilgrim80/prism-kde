# Evidenze strutturali R3-E2b

`comparison.json` conserva9 proiezioni REFERENCE_MATCH delle tracce E1: single, two e curve_absent per2021/2025/2026. Sono24 eventi di selezione background/second, con indici nella traccia completa e prima occorrenza della relazione ripetuta. Le tracce e l'harness E1 sono fissati tramite SHA-256; non vengono rigenerati.

OrderHarness.java E1: righe10–17 definiscono role/root/bg;21–25 costruiscono istanze univoche r/b/c nei casi scelti. Soltanto in questi scenari controllati i simboli sono mappati a tre identità E2a distinte. Non è una fusione generale per nome. Il contesto C++ riceve la spec effettiva della singola traccia. La lettura di `r.background->b` dimostra una selezione, non necessariamente una richiesta getTone(b): curve_absent è il controesempio.

Il nuovo runner `tests/dynamic_role_dependency_reference.py --executable <dynamic_role_dependency_tests>`:

1. Verifica digest e proiezione E1 contro il nuovo JSON.
2. Invia soltanto dati al C++ in modalità replay.
3. Confronta esattamente spec, coordinate evento, tipo, destinazione e ripetizioni.
4. Fallisce come MISMATCH per qualunque differenza, senza epsilon o numerica cromatica.

Nessuna callback Java/C++ viene eseguita da questo confronto. L'harness Java E1 è stato rieseguito separatamente nel preflight:88 tracce,3 processi (due normali e -Xint),5 limiti esterni,3 NullPointerException attese, identico al checkpoint. Il risultato è registrato in validation.json. Metodi originali e contenitori strumentati mantengono i limiti descritti nel README E1.

Il manifest sources.sha256 è identico a quello E1:26 sorgenti Java/DEX verificati in sola lettura. L'indice E1 S01–S24 fornisce coordinate e hash dei metodi; nessuna nuova affermazione di esecuzione DEX/ART.

Le14 modalità unitarie C++ coprono vuoto, foglia, catena, relazioni multiple e pairA/B, ripetizioni, stesso nome/istanze diverse, target non raccolti/foreign poi aggiunti, ciclo, autoreferenza, contesti distinti e passaggi fra contesti, stati absent/not_observed, filtri di scope/provenienza, errori di input, ordine diverso di registrazione dei nodi. Sono DESIGN_CHOICE, non nuovi comportamenti certificati Android. Il JSON separa8 scelte progettuali e5 UNVERIFIED; zero MISMATCH osservati nel confronto limitato.

I casi pair E1 distinguono staticamente e sperimentalmente letture base2021 e peer getTone2025/2026; non sono convertiti automaticamente da nomi o dalla sola presenza di `a.pair` in archi fra oggetti. I membri delle coppie sono supportati dal tipo e dai test, con provenienza dichiarata, senza rivendicare un nuovo differenziale runtime completo dei pair.

`validation.json` conserva risultati e digest dei log; `integrity.json` conserva lo snapshot iniziale, l'unica estensione preesistente CMake e gli hash dei nuovi artefatti, esclusa l'autoreferenza del registro stesso. Nessuna vecchia fixture modificata. Nessuna equivalenza numerica/ART dedotta dalle corrispondenze strutturali.
