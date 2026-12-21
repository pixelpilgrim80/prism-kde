# PRISM Monet 5.3.x · Contratto di stato, protezione manuale e resilienza

Questo documento formalizza i contratti operativi di PRISM Monet 5.3.x
(edizione statica per KDE Plasma 6 Wayland, gate Q01–Q06).
I contratti di sicurezza e sovranità utente restano invariati attraverso
gli aggiornamenti del core cromatico (`libprism_m3e`, `libprism_rmcc`,
traduttore semantico KDE `5.3.10`), isolati tramite `recipe_id` (`static-<sha256>`).

---

## 1. Contratto `MANUAL_CHANGE_PRESERVED` (durata e precedenza)

### Precedenza (`USER_EDIT > PRISM_AUTOMATION`)
Qualsiasi modifica utente rilevata ha precedenza assoluta rispetto a:
- cambio di sfondo (`INTERACTIVE`),
- catalogazione preventiva (`PREWARM`),
- cambio di ricetta (`recipe_id` / generazione),
- rigenerazione di un record privato corrotto del catalogo (`catalog/<digest>.json`).

Le condizioni che attivano la protezione sono:
1. Slot `.colors` attribuito (`PrismMonetLight` / `PrismMonetDark` o alternativo) modificato rispetto al payload registrato in `desktop.json["catalog"]`.
2. File `.colors` omonimo non attribuito a PRISM già presente nel percorso utente.
3. Chiavi gestite in `kdeglobals` (`owned`, `AccentColor` esplicito, `accentColorFromWallpaper=true`, o proiezione divergente non corrispondente a una scelta KCM osservata nella corsa corrente).
4. Selezione KDE (`General/ColorScheme`) impostata su uno schema estraneo (non PRISM): in questo caso gli schemi PRISM inattivi possono restare aggiornati (`SLOTS_PUBLISHED`), mentre la palette attiva dell'utente non viene mai alterata.

### Durata
- **Nessuna scadenza temporale (no TTL).**
- La protezione persiste attraverso cambi di sfondo, prewarm, riavvii del servizio e riavvii di sistema finché la divergenza manuale esiste.
- `--restore` applica ripristino selettivo (`RESTORED_SELECTIVELY`): conserva i file/chiavi modificati dall'utente e mantiene l'attribuzione storica in `desktop.json["catalog"]` per gli slot trattenuti, così che un riavvio futuro continui a proteggerli.

### Condizioni esplicite di uscita
La protezione decade solo in seguito a un'azione esplicita dell'utente:
- Ri-selezione esplicita di uno schema PRISM nel KCM (con riallineamento osservato nella stessa corsa) o ripristino manuale delle chiavi `kdeglobals` ai valori dello schema PRISM (anche su `UNCHANGED_COLORS`, rimuovendo `"protection"` da `desktop.json`).
- Rimozione/ripristino manuale del file `.colors` modificato o omonimo.

---

## 2. Contratto della ricevuta su persistenza incerta

### Livello 1 — Catalogo privato (`catalog/<digest>.json`) e coda (`queue/esiti/<digest>.json`)
- **Durabilità prima della ricevuta**: `catalogo.publish()` scrive `record.pending`, esegue `flush()` + `fsync(file)`, pubblica atomicamente con `os.replace(pending, target)` e sincronizza la directory con `fsync(catalog)`.
- **Regola di emissione `READY`**: `tentativo.py` emette e persiste (con `fsync(file)` + `os.replace` + `fsync(esiti)`, campo `"persistence": "confirmed"`) una ricevuta `READY` **solo dopo** che `target` esiste su disco e supera `catalogo.validate()`.
- **Preemption `INTERACTIVE > PREWARM`**: i marker `queue/.interactive.wants/<pid>-<token>.want` sono protetti da `fcntl.flock(LOCK_EX | LOCK_NB)`; in caso di `SIGKILL`, il kernel rilascia il lock e `interactive_wanted()` rimuove automaticamente i marker stantii.
- **Source of truth e riconciliazione al riavvio**:
  - Crash **prima** di `os.replace`: `target` è assente, nessuna ricevuta `READY`. Al riavvio `cleanup_incomplete_staging()` (sotto `.worker.lock`) elimina `.staging-*` e `*.pending` orfani; la scansione successiva riproduce l'asset.
  - Crash **dopo** `os.replace` ma **prima** della ricevuta in `esiti/`: `target` esiste ed è validato. Il catalogo privato fa fede: lookup e rilancio riconoscono immediatamente `READY / catalog_already_ready` senza ricalcolo.
  - Ricevuta corrotta/tronca in `esiti/<digest>.json` e record regolari `catalog/<digest>.json` corrotti/tronchi: spostati atomicamente in `.quarantine/` (con `fsync` directory, conservazione forense) e rigenerati pulitamente come `MISSING`, senza toccare `desktop.json`, gli schemi KDE o `MANUAL_CHANGE_PRESERVED`.
  - **Eccezioni di sicurezza mai quarantennate**: symlink (`ENTRY_SYMLINK`) e divergenza di ricetta su record strutturalmente integro (`RECIPE_MISMATCH`) restano errori espliciti.

### Livello 2 — Journal Desktop (`desktop.json`)
- Ogni transazione su slot `.colors` e/o `kdeglobals` persiste prima `"pending"` (`"persistence": "pending"`, `QSaveFile::commit()` + `syncDirectory()`), poi applica le modifiche, verifica readback e notifica, e solo al termine scrive la ricevuta terminale (`"persistence": "confirmed"`, senza `"pending"`).
- **Crash o `SIGKILL` prima della ricevuta terminale**: al riavvio `Desktop::recoverPending()` precede sempre osservazione e lookup, riconcilia `kdeglobals` e gli slot (rimuovendo `.prism-monet-owned-*` orfani e preservando eventuali modifiche utente sopravvenute), rimuove `"pending"` e registra `RECONCILED`.
- **Arresto pulito (`SIGTERM`/`SIGINT`)**: `prism-monet-bin` gestisce i segnali tramite self-pipe POSIX + `QSocketNotifier`, invocando `LiveController::stop()` per preemptare l'eventuale prewarm e rilasciare `controller.lock` entro il budget systemd (`TimeoutStopSec=15s`).
