# Evidenze strutturali identità — R3-E2a

2026-11-05. Fixture in `dynamic-role-identity-r3e2a/`. Non è un corpus cromatico e non modifica le88 tracce R3-E1 o i precedenti attesi numerici.

| Artefatto | Contenuto |
|---|---|
| IdentityProbe.java | Casi Java minimi su istanze, nomi, proprietà e schema |
| sources.sha256 |26 fonti recuperate, byte-identico al manifest E1 |
| comparison.json | Osservazioni Java, confronti C++, classificazioni e limiti |
| integrity.json | Hash iniziali/finali e risultati del checkpoint; escluso dalla propria autoreferenza |

Il runner `tests/dynamic_role_identity_reference.py` compila sotto /tmp i getTone originali interi e il wrapper originale DynamicColor$Builder$$ExternalSyntheticLambda0, con contenitori minimi di supporto. La fonte DynamicColor e quella DynamicScheme vengono anche controllate staticamente per l'assenza di equals/hashCode ridefiniti. Non viene compilato l'intero costruttore DynamicScheme/Builder Android; TonalPalette è uno stub di tipo per il wrapper, mai campionato. Il C++ collegato al confronto usa solo il nuovo target e non valuta alcuna callback.

## Dodici osservabili REFERENCE_MATCH

| Caso | Proprietà confrontata |
|---|---|
| same_name_distinct_instances | Stesso nome diagnostico, istanze distinte |
| same_name_distinct_definitions | Stesso nome, proprietà diverse; il Java dimostra anche toni diversi, il C++ distingue solo descrittori |
| role_alias_same_identity | Un alias/lookup della medesima istanza conserva l'identità |
| context_alias_same_identity | Copia/alias del medesimo contesto conserva l'identità |
| equal_context_values_distinct_instances | Stessi valori e spec non impongono identità uguale |
| version_2021 | Selezione della proprietà precedente alla soglia2025 |
| version_2025 | Selezione della proprietà di override |
| version_2026 | L'override2025 resta applicabile senza altro override |
| absent_background | Proprietà base assente |
| null_override_removes_background | L'override selezionato annulla la precedente proprietà, senza fallback |
| distinct_callback_instances | Istanze di callback distinguibili anche con corpo/valori analoghi; C++ usa chiavi opache distinte |
| callback_binding_not_absent | Un binding dichiarato resta presente; un eventuale ritorno null Java non significa che la Function sia assente |

Le osservazioni extra `OBS_same_name_java_tones` e `OBS_present_callback_result_null` sono **solo Java**:40/70 nei bit e ritorno null di una Function presente. Non vengono confrontate con risultati cromatici C++, che non esistono in questa fase. Le dodici corrispondenze riguardano le distinzioni strutturali della tabella, non l'equivalenza delle callback o dei motori.

Nove voci **DESIGN_CHOICE** nel JSON: token di ambito, chiavi d'istanza esplicite, errori del registro, snapshot immutabili di definizione e contesto, richieste valore, chiavi opache dei binding, soglie ordinate, sottoinsieme autonomo dei dati schema. Non sono comportamenti attribuiti ad Android. In particolare una catena Java di override costruita artificialmente fuori ordine non viene dichiarata equivalente all'ordinamento per soglia scelto dal C++.

Cinque voci **UNVERIFIED**: risultati delle callback; schema completo/downgrade/palette; catalogo e grafo completi; identità fra processi; uso concorrente del registro. **MISMATCH:0** nel confronto dichiarato. I numeri12/9/5 sono conteggi di voci di evidenza, non conteggi equivalenti di test numerici.

## Test C++ strutturali

Dodici CTest corrispondono alle richieste del checkpoint: same_name,lookup,missing,duplicate,contexts,versions,absent,null_override,requests,stability,invalid,order. Verificano inoltre copia del draft senza mutazione del registrato, stabilità dopo1000 inserimenti, sopravvivenza dello snapshot tramite alias, zeri con segno, nomi facoltativi, handle foreign e di registri distrutti, enum/binding invalidi. Gli errori intenzionali sono assert sul protocollo C++, non differenziali Java.

Il test offline fixtures confronta l'output strutturale C++ con la cattura conservata. Il test Java opt-in ricompila gli originali, esegue modalità normale e -Xint e richiede le stesse osservazioni; verifica gli hash prima/dopo. Un MISMATCH o una diversa caratterizzazione fallisce. `--capture` richiede le fonti e rifiuta di sovrascrivere comparison.json; CTest non lo usa.

```sh
python3 -B tests/dynamic_role_identity_reference.py --executable /percorso/dynamic_role_identity_tests
python3 -B tests/dynamic_role_identity_reference.py \
  --sources /home/francesco/Progetti/googlebook-recovery/analysis \
  --executable /percorso/dynamic_role_identity_tests
```

Le fonti originali sono lette soltanto. Nessuna valutazione di callback nel modulo, nessuna nuova parità HCT/ARGB o attestazione ART. [API identità](../../specs/dynamic-role-identity-api.md), [API contesto](../../specs/dynamic-scheme-context-api.md), [rapporto](../../reports/phase-3e-r3e2a.md).
