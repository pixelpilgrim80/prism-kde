# Mapping Monet Ruby → KDE, policy R1

Questo mapping appartiene all'adattatore KDE, non a Google. Usa soltanto `monet/engine.h` e `Catalog::ruby`. Input R1: otto varianti generabili, spec richiesta 2021/2025, PHONE, contrasto finito. La spec effettiva è quella restituita dal core; 2026 richiesto è rifiutato, anche se il core potrebbe degradarlo. Content/CMF restano errori espliciti.

`main` è lo schema richiesto; `opposite` cambia soltanto Light/Dark nello stesso input, senza cambiare seed, contrasto, variante o spec richiesta. Tooltip e Complementary adottano questo secondo schema come **POLICY**, senza mescolare foreground e background di contesti diversi.

## Colori serializzati

| Set | Contesto | BackgroundNormal | BackgroundAlternate | ForegroundNormal Active | ForegroundNormal Inactive |
|---|---|---|---|---|---|
| Window | main | surface | surface_container_low | on_surface | on_surface_variant |
| View | main | surface_container_lowest | surface_container_low | on_surface | on_surface_variant |
| Button | main | secondary_container | secondary_container | on_secondary_container | on_surface_variant |
| Selection | main | primary | primary | on_primary | — |
| Selection Inactive | main | secondary_container | secondary_container | — | on_secondary_container |
| Tooltip | opposite | surface_container | surface_container_high | on_surface | on_surface_variant |
| Complementary | opposite | surface_container | surface_container_high | on_surface | on_surface_variant |
| Header | main | surface_container | surface_container_high | on_surface | on_surface_variant |

Per ogni set vengono scritti due gruppi completi, `[Colors:Set]` e `[Colors:Set][Inactive]`. Il formato annidato è letto da KF6 6.31; non è una sezione duplicata. Ogni gruppo contiene due background, otto foreground e due decoration. Non si affidano colori mancanti ai default del sistema.

| Chiave negli altri set | Ruolo Ruby | Categoria |
|---|---|---|
| ForegroundInactive | on_surface_variant | DIRECT nel contesto main; POLICY per opposite |
| ForegroundActive | primary | POLICY |
| ForegroundLink | primary | POLICY: Ruby non definisce un ruolo link |
| ForegroundVisited | tertiary | POLICY: Ruby non definisce visited link |
| ForegroundNegative | error | DIRECT nel contesto main, salvo Button |
| ForegroundNegative in Button | on_error_container | POLICY, entrambi i modi/stati |
| ForegroundNeutral | tertiary | POLICY: non è la palette neutral né un ruolo warning Ruby |
| ForegroundPositive | secondary | POLICY: nessun ruolo success Ruby |
| DecorationFocus | primary | POLICY |
| DecorationHover | secondary | POLICY |

In Selection tutte le otto chiavi foreground e le due decoration usano `on_primary` in Active, `on_secondary_container` in Inactive: **POLICY** per conservare leggibilità sullo sfondo selezionato. Non si inventano ruoli come on_primary_error. Le distinzioni cromatiche di stato/link sono quindi sospese nel testo selezionato.

Le associazioni surface/on_surface a Window e foreground ordinario sono **DIRECT**; la scelta di contenitori, button tonale, accento di Selection, alternanza delle righe e Header è **POLICY**. La classificazione esatta per ogni campo e contesto è negli artefatti `mapping-light.tsv` e `mapping-dark.tsv`. Una scelta di contesto opposite è sempre policy, anche quando il ruolo interno mantiene la propria semantica.

Positive e Neutral non garantiscono rispettivamente verde e ambra; le varianti Monochrome possono eliminare le distinzioni di hue. Il mapping non attribuisce tali convenzioni a Ruby e non sostituisce etichette o icone con il solo colore.

### Decorazioni delle finestre

`WM/activeBackground=surface_container`, `activeForeground=on_surface`; `inactiveBackground=surface_container`, `inactiveForeground=on_surface_variant`, sempre nel contesto main, categoria **POLICY**. Sono coerenti con Header. Non vengono emessi campi blend legacy. La verifica nativa legge le quattro chiavi con KConfig; l'uso visivo dipende dalla decorazione/KWin e non viene simulato attivando il tema.

## Stati e colori derivati

| Dato | Categoria | Regola R1 |
|---|---|---|
| Inactive | POLICY | Colori Monet espliciti nei sottogruppi; effetti e tint automatico della selezione disattivati |
| Disabled foreground e decoration | DERIVED | KDE applica `KColorUtils::mix(foreground, BackgroundNormal, 0.55)` |
| Disabled background | DERIVED, identità | Nessun effetto globale di intensità/colore: conserva il background Monet |
| Disabled Selection | DERIVED | KColorScheme usa Window Active e poi applica gli effetti Disabled, non Selection Inactive |
| Active/Link/Visited/Negative/Neutral/Positive background API | DERIVED | KColorScheme li calcola con `KColorUtils::tint` da NormalBackground e corrispondente foreground; non sono chiavi RGB serializzate |
| QPalette tooltip | POLICY KDE osservata | createApplicationPalette usa il tooltip Active in tutti i gruppi QPalette; KColorScheme esplicito mantiene invece gli stati distinti |
| Shade 3D | DERIVED KDE | Dallo sfondo Monet; `[KDE] contrast=7` è policy di contrasto dei bordi, distinta dal contrast level Monet=0 |

Configurazione: Disabled `Enable=true`, `IntensityEffect=0`, `ColorEffect=0`, `ContrastEffect=1`, `ContrastAmount=0.55`; Inactive `Enable=false`, `ChangeSelectionColor=false`. Questi coefficienti sono policy dell'adattatore; non sono derivati da Breeze né attribuiti a Google. General contiene soltanto Name e shadeSortColumn=false.

Riferimenti di formato: [KColorScheme](https://api.kde.org/kcolorscheme.html), [sorgente KF6 6.31](https://github.com/KDE/kcolorscheme/blob/v6.31.0/src/kcolorscheme.cpp), [manuale Colors](https://docs.kde.org/stable_kf6/en/plasma-workspace/kcontrol/colors/). Le regole sopra sono anche verificate sul sistema installato dal test nativo isolato.

## Contrasto dichiarato

Criterio: WCAG 2.2, SC 1.4.3, livello AA per testo di dimensioni normali, rapporto almeno **4.5:1**. È un requisito dell'adattatore per le coppie esplicite foreground/background dei due artefatti di default: tutti gli otto foreground sul BackgroundNormal, il testo normale su BackgroundAlternate e i due testi WM. Il testo di una finestra senza focus rimane testo abilitato e viene controllato. Non è una certificazione WCAG dell'intera UI.

Per decoration il criterio testuale è **NOT_APPLICABLE**; un contrasto non testuale dipende da disegno e adiacenze reali, quindi non è garantito dal solo schema KDE. Per Disabled il rapporto viene registrato dal test nativo, ma il criterio testuale non è imposto: i componenti UI disabilitati rientrano nell'eccezione di SC 1.4.3. InactiveText come ruolo testuale non viene confuso con un componente disabilitato. Il controllo non verifica la distinzione link/testo in assenza di sottolineature.

Per altri input l'API `audit()` riporta anche **INSUFFICIENT** senza correggere i colori o impedire la serializzazione. Non si promette che ogni variante/seed/livello di contrasto soddisfi il requisito dei due esempi. Nessuna soglia universale è applicata a decorazioni, sfumature o tutte le coppie immaginabili.

Durante il collaudo iniziale, `error` su Button Dark misurava **4.1476727774544049:1**, sotto 4.5. È stato quindi scelto esplicitamente `on_error_container` per ForegroundNegative di Button in entrambi i modi; nessun ARGB Ruby è stato modificato. La policy finale è fissata nel codice e nella tabella, non selezionata automaticamente in base a una soglia.

[WCAG 2.2 SC 1.4.3](https://www.w3.org/TR/WCAG22/#contrast-minimum) definisce il criterio adottato. `contrast.tsv` contiene rapporti, classificazione e risultato di ogni coppia; gli stati Disabled sono nella validazione nativa.
