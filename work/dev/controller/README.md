# Monet KDE Theme Controller R7 (0.4.0-2)

Native Plasma integration (0.4.0), explicitly opt-in:

    monet-kde-theme-controller --kde-inspect
    monet-kde-theme-controller --kde-apply --generation /explicit/current.json --mode dark
    monet-kde-theme-controller --kde-observe --screen 0 --mode follow-kde --output ~/.cache/monet-kde/screen-0

The first command only reads KF6 state. The latter two request real session
application and must be run only when the user wants to change colors.
The R4 development/tests never run them on the real session.

R4 validates the same producer v2 receipt as R3, registers both Light/Dark files
under KDE's GenericDataLocation/color-schemes, then invokes the public
plasma-apply-colorscheme CLI. A read-only native KF6 helper checks selection,
scheme hash and effective Window polarity. KDE owns KConfig, accents and change
notifications; Monet does not write kdeglobals or broadcast private signals.
Existing user accents are preserved and can change effective colors. KConfig
immutable selection is respected. ColorSchemeManager is application-scoped,
so it is not used as a desktop-wide applicator.

The native catalog uses at most four R7 files: MonetKDE-R7-Light-1/2.colors
and MonetKDE-R7-Dark-1/2.colors. Two slots per polarity are necessary because
plasma-apply-colorscheme skips the currently selected basename even after its
contents change. An identical intact copy is reused; otherwise the inactive
slot is updated atomically and selected with the public KDE CLI. No temporary
selection or direct kdeglobals edit is needed. Light/Dark follows the policy
above, independently of slot numbers. Returning to a previous wallpaper reuses
or replaces one of these slots, never creates a generation-named catalog entry.

R7 copies have an explicit comment marker and a SHA-256 of the complete body.
Only intact managed copies at the four exact reserved paths may be replaced.
A preexisting user file, a symlink, or edited managed bytes cause a conflict;
Monet does not overwrite them or allocate another namespace. Similar names and
all historical generation-named schemes remain untouched. Original producer
.colors files are immutable inputs. Only the catalog label and comment header
are added to a copy; every chromatic value is preserved.

Both copies are staged before either destination is committed. A staging write
failure prevents application and removes temporary files. A later commit or KDE
application failure is reported without automatic rollback; the bounded catalog
may already contain a prepared copy, but the controller never declares success
without KF6 selection/hash/polarity readback. No recovery journal, cleanup daemon,
or additional service is required. Restart discovers the same four slots.
History in the producer's publication/cache directory is outside this catalog
bound; R7 does not delete it or the previously registered schemes.

Isolated R7 tests cover catalog reuse, collisions, write failure, restart,
Light/Dark, equivalent wallpapers and an open offscreen Qt client's palette
notification. Graphical propagation in a real Plasma session remains pending
explicit user authorization. Run the integrated battery with
`python3 -B controllers/theme/packaging/build_r7.py` after configuring/building
controllers/theme in dist/monet-kde-r7/build-controller and completing the
r7_study.py prerequisite. The battery builds and checks the package without
installing it. Reports: reports/monet-kde-r7/.

Native automation consumes the existing Wallpaper Observer's generated events
over stdout, using --event-driven. It adds no wallpaper/publication polling and
does not watch KDE configuration. Source signals, file notifications and owner
changes feed the existing debounced single-worker pipeline. Superseded worker
results are discarded before publication; a queued event superseded by a newer
current.json is skipped. A completed new source produces one apply request.
Repeated sources do not reassert a manually changed scheme. An error is reported
without automatic rollback/reassertion. A later new wallpaper may apply again.

Follow KDE samples the current effective KF6 Window palette on each new source,
following the existing controller polarity policy. It does not subscribe to a
global dark-mode preference or force a color mode. Select light/dark explicitly
for a fixed policy. There is one global Plasma scheme: choose one authoritative
wallpaper source; do not run competing screen instances.

SIGTERM/SIGINT stop the observer and prevent subsequent requests. An application
already submitted to KDE may finish before shutdown returns. No rollback occurs
on stop, so the user's current selection stays in place. An optional, unenabled
monet-kde@.service accepts an explicit numeric screen instance. No activation or
enablement is performed by packaging/tests. See the R4 specification and report
for the unexecuted live procedure and test scope.

The sections below describe the preserved R1/R2/R3 laboratory commands. Their
laboratory-only restrictions apply to those commands, independently of R4's
explicit native actions.

Pure Python 3 planner, optional C++ KF6 read-only compatibility tests. No executor,
resident process, runtime adapter linkage, Googlebook dependency or session bus.

```
monet-kde-theme-controller --inspect --state /tmp/lab/kdeglobals --json
monet-kde-theme-controller --plan --mode follow-kde --generation /tmp/lab/generations/ID --state /tmp/lab/kdeglobals --output /tmp/lab/plans --json
```

`--state` is mandatory: a caller-supplied effective KDE palette snapshot, never an
automatically discovered live configuration. It must include Colors:Window
BackgroundNormal and ForegroundNormal as RGB triples; General/ColorScheme is
informational. R1 parses a simple snapshot, not the full KConfig cascade.
Follow KDE compares 299R+587G+114B of Window background and foreground: positive
difference >=10000 selects light, negative <=-10000 dark, otherwise reject.
This is a controller policy, not a claim about KDE's universal dark-mode API.
No clock policy. `--apply` is unrecognized. All outputs are JSON; --json requests
compact machine output. Exit 0 success, 2 invalid input/CLI/I/O.

Input directory: metadata.json, MonetKDELight.colors, MonetKDEDark.colors and
controller-input.json. Parent current.json must match metadata structurally.
metadata requires generation (64 hex opaque producer ID), source_sha256,
light_path/dark_path (absolute fixed local paths), generation_event.origin,
optional screen/activity/containment. Paths to source images are never followed.
A current pointer proves only freshness within that publication root, not against
a newer event elsewhere. The caller must submit the authoritative publication.

Receipt v1 requires version=1, generation, source_sha256, metadata_sha256,
light_sha256, dark_sha256. Hashes are SHA256 of exact bytes; source hash is
cross-checked as a provenance assertion, not revalidated against image bytes.
Metadata generation ID is opaque; controller does not reproduce the adapter's
internal Qt serialization or content-address formula. Receipt binds roles and
metadata to the bytes approved by the caller. It is not a signature, cannot
establish authenticity against a party replacing both receipt and files, and
must come from a trusted integration boundary for R2.

Existing Wallpaper Adapter R3 publishes all metadata fields but no receipt.
In a laboratory copy, keep absolute paths aligned and run:
`python prepare_input.py /tmp/lab/generations/ID`.
This explicit bridge seals supplied bytes, does not verify their origin, and
refuses an existing receipt. Controller never silently seals inputs itself.
Older wallpaper publications lacking event provenance require a caller envelope.
KDE Color Adapter seed metadata alone has no source/event/generation identity:
the caller must provide those fields, original adapter metadata as additional
metadata, both serialized schemes, and a current publication pointer. Tests
consume actual exports from both adapters without regenerating any color.

Supported schema is the adapter R1 profile: seven complete color sets, explicit
Inactive subgroups, twelve RGB roles each, WM, KDE contrast and effect policy.
Unknown groups/roles, incomplete roles, unsupported effect/tint policies and
symlinks are rejected. Files limited to 1 MiB, regular files only, duplicate
JSON/INI keys rejected. This is deliberately narrower than all valid KDE schemes.
Use a private caller-owned lab directory; R1 does not promise resistance to a
hostile same-user process renaming parent directories during reads/publication.

Plans describe create-only user scheme installation, KConfig merge intent,
notifications, snapshot digest, prerequisites and rollback. plan_id is deterministic
for identical input and state; changed snapshot yields a different plan. Writing
an identical plan preserves its timestamp; publication uses fsync plus create-only
hard-link from a temporary file. No scheme file or KDE config is ever written.
Generated KConfig palette is the adapter's exact palette intent, not a reimplementation
of KDE applyScheme accent transformations. R2 must resolve accent, KConfig cascade,
immutable flags, frameContrast defaults and Header behavior before execution.

Test-only simulation owns a newly allocated TemporaryDirectory and exposes no
external destination parameter. It models a single config write with a durable
before/after journal, interrupted atomic replacement, recovery and conflict
refusal. It does not certify future multi-file executor crash consistency.

R2 adds automatic receipt.json v2 consumption and accepts current.json directly
as --generation. Legacy manually sealed controller-input.json v1 remains supported.

Isolated execution only:

    monet-kde-theme-controller --init-test-root
    # Populate returned root/config/kdeglobals with a laboratory snapshot.
    monet-kde-theme-controller --execute --test-root /tmp/monet-controller-lab-... --generation /lab/current.json --mode dark
    monet-kde-theme-controller --rollback --test-root /tmp/monet-controller-lab-...
    monet-kde-theme-controller --recover --test-root /tmp/monet-controller-lab-...

Only explicit private owned 0700 test roots under /tmp with the v2 marker are
accepted. Config and scheme directories are pinned with O_NOFOLLOW descriptors;
all mutations are relative to those descriptors. No D-Bus notification is sent.
Never point test directories at a session. HOME/XDG variables do not authorize
other destinations. No system schema is modified or pacman command executed.

The executor installs both uniquely named schemes and merges the chosen palette
into the test kdeglobals. AccentColor and KConfig flags are rejected. This is a
restricted KConfig file simulation; it does not implement system cascade or
Plasma applyScheme. Before-images, modes and post-images are durable in a bounded
journal. Each file is staged, fsynced and renamed independently, followed by a
directory fsync. Recovery rolls back unfinished prefixes. The advisory flock
needs no stale PID cleanup: process exit releases it. Committed rollback is
available for the latest transaction. An identical request is a no-op.

Rollback restores only a matching post-image; an external different image is
preserved with a conflict diagnostic. A corrupt/incomplete JSON journal blocks
new execution for explicit inspection. Staged orphan files are harmless and are
not installed. Fault injection is exposed through --fault for laboratory tests.
Tests also use abrupt os._exit in a child to exercise restart recovery.

Concurrency scope: cooperating executors are serialized. Compare-before-rename
is not a kernel compare-and-swap against arbitrary external writers. A writer
ignoring the lock can race in that interval, including during rollback. R2 does
not certify preservation against that adversarial race, power loss, malicious
same-UID directory relocation/mounts, or session-wide transactions. No multi-file
atomicity or graphical propagation is claimed. See the R2 report for classification.

R3 automatic laboratory integration (0.3.0):

    monet-kde-theme-controller --watch --test-root /tmp/monet-controller-lab-... --generation /explicit/publication/current.json --mode dark --interval 1 --iterations 10

The explicitly selected publication root is the caller's authority. Polling
captures and validates one complete v2 generation per tick and passes those same
verified bytes to the executor. A new generation applies automatically; duplicate
polls do not overwrite manual laboratory changes. Restart revalidates and uses
executor idempotence. Zero iterations runs until interrupted (exit 130); a positive
count bounds the run. JSON lines report committed applications and final stop.
Intervals must be finite and at least 0.05 seconds. No service is installed.

One watcher per test root is enforced by a lifetime flock. One publication stream
is supported: screen/activity/containment must remain equal to the first accepted
context. Context changes, replay within a watcher lifetime, tampering, missing
publication and transaction errors stop the watcher with exit 2. No automatic
retry, silent R1 fallback or automatic recovery/reapplication loop is provided.
An interrupted transaction retains R2 recovery semantics: inspect/recover and
retry explicitly. Polling coalesces changes between ticks; it cannot promise to
observe every wallpaper event. There is no durable global event ordering or
anti-replay across restart. Multi-screen arbitration and session authority are
not inferred from producer metadata. Follow KDE samples the laboratory palette
on each accepted new generation; it does not subscribe to live mode changes.

This applies palette bytes to the isolated kdeglobals only. R2's concurrency,
KConfig and graphical propagation limitations remain; no desktop backend, KDE
notification, KWin transition or claim of full Wayland integration is added.
Googlebook Phase 47 correlations are documented in the R3 report and retain their
STATIC_OBSERVATION / REVIEW classification.
