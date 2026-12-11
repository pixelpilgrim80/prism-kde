# monet-kde-wallpaper R4 integration (0.1.0-5)

R4 adds --event-driven to --observe. This opts out of the existing 30-second
reconciliation and KDE configuration watchers. It retains wallpaperChanged,
activity/service-owner changes, source file/directory notifications, debounce,
deduplication and superseded-worker checks. No palette is applied by this binary;
the R4 Theme Controller consumes generated JSON events and delegates application
to plasma-apply-colorscheme. Stopping observation prevents further publications.
The default observe-only behavior below is retained for compatibility.

Explicit image pipeline and opt-in Plasma observer. Never applies a scheme, changes a wallpaper, installs a daemon or writes KDE globals.

```
monet-kde-wallpaper --image /path/wallpaper.png --output /tmp/monet-lab --json
monet-kde-wallpaper --image /path/photo.jpg --variant vibrant --spec 2025 --contrast 0.5 --output ./lab
monet-kde-wallpaper --list-sources
monet-kde-wallpaper --observe --screen 0 --activity UUID --output /tmp/monet-observe --json
```

`--variant`: monochrome, neutral, tonal_spot (default), vibrant, expressive, fidelity, rainbow, fruit_salad. Content and CMF are rejected because the existing core does not support them. `--spec`: 2021 or 2025 (default). Actual engine fallback is reported in `effective_spec`; 2026 is not accepted. Contrast must be finite in [-1,1]. Output directory is mandatory and should be a user/laboratory directory. Direct image mode needs no display server or D-Bus. PNG/JPEG only, detected by content using Qt6 Gui QImageReader; no additional image plugin package required. Other formats and animated/multi-image files are deliberately rejected. PNG requires a complete chunk container ending in IEND (no trailing bytes); JPEG requires final EOI (no trailing bytes). This intentionally rejects permissively decodable partial files.

Decode reads one bounded in-memory snapshot (64 MiB encoded maximum). Headers and decoded images must have positive dimensions, <=16384 on each edge and <=32 million pixels. Qt reader default allocation limit applies too. No decoder-side resize: EXIF orientation is applied first; valid embedded profiles are converted through Qt QColorSpace to sRGB, absent/invalid profiles are assumed sRGB. Straight ARGB32 sampled at the exact existing host pixel centers is composited on opaque white with integer rounding in encoded sRGB, including fully transparent pixels. This explicit policy does not claim equivalence with Plasma background rendering. The quantizer vector now contains only the first sampling pass (normally at most 12544 pixels; elongated images can reach 16384). Qt still decodes the full image to preserve orientation, ICC handling and exact sampled pixels. Decoded storage can reach 256 MB for 64-bit PNG, with additional bounded conversion copies and the 64 MiB snapshot; Qt reader allocation limits also apply. No process-wide allocator limit is imposed. Plasma continues to display the original file.

The core receives owned, top-left, row-major, straight opaque ARGB32 sRGB. Its unchanged prepare_raster does the two host pixel-center nearest passes and derives maximum_colors from original oriented area. Celebi invokes existing Wu + WSMeans; PendingWallpaperColors, MainColors with android_bitmap_put population order, and SeedSelector run without precalculated seed. The ordinary SeedSelector style is used for supported variants. Hints are explicit from_bitmap (4); brightness hints are not inferred. Native Skia sampling parity remains OPEN. Semantic light/dark engine roles and complete populations appear in JSON metadata.

Population totals may be smaller than the sampled pixel count: Ruby WSMeans can stop before its first population recomputation, and Android Map.put replaces colliding ARGB swatches. The adapter checks only that the final total does not exceed sampled pixels; it never normalizes or recomputes populations. The permanent orange-cube PNG regression expects 25 for 12544 sampled pixels, seed #fffb8303.

Output consists of immutable SHA-256 named generation directories containing Light/Dark `.colors` and `metadata.json`. Atomic `current.json` is the commit pointer and contains absolute paths. Readers should read that pointer once to get a consistent pair. QSaveFile, same-filesystem temporary directory rename and a writer lock prevent incomplete publications; existing generations are checked before reuse. No encoded/decoded image is saved. Previous generations are retained for review; cleanup is manual. Repeated identical input/options/path produce identical bytes and no manifest rewrite. Directory relocation changes absolute metadata paths; cross-directory metadata bytes are not promised identical.

Plasma uses only Introspect, a fixed read-only evaluateScript for screen/activity/containment/plugin identities, and wallpaper(uint) for live configuration. wallpaperChanged(uint), service owner changes, source-file/directory/config-file watchers and a 30-second reconciliation timer trigger debounced refresh (400 ms). The timer is needed because wallpaperChanged is emitted by setWallpaper and is not a universal rendered-frame change signal. Worker results are discarded if invalidated; identity and content hash are checked again before publishing. One worker runs at a time. SIGINT/SIGTERM stop cleanly after the bounded worker completes. Errors are JSON events; the loop remains available for recovery. A missing session bus is reported immediately.

R1 supports only an active connected containment with plugin org.kde.image and an explicit local regular file, PreviewImage exactly "null", animation disabled and no URL query/fragment. A preview in the settings dialog is rejected instead of incorrectly using Image. This represents the configured static image, not proof of the rendered frame during transitions, scaling or crop. Image packages/directories (including resolution/day-night selection), slideshow and all dynamic/unknown plugins are unsupported: no guessed file is used. Inactive activities remain listed separately and cannot be processed as a visible source. No first-monitor default: --observe needs a selector; ambiguous selectors report alternatives. Screen IDs are Plasma logical IDs, not connector names. Session bus loss is retried at bounded reconciliation using the explicit DBUS_SESSION_BUS_ADDRESS; signals are re-subscribed after reconnect. A changed address requires restarting the CLI. Plasmashell owner replacement on the same bus is supported.

Build from the full source tree with MONET_BUILD_WALLPAPER_ADAPTER=ON, or build this directory independently with the existing installed MonetKDE/MonetEngine 0.1.0 API plus source-tree internal headers (compile-time only). The core public installation API is intentionally unchanged. Runtime requires Qt6, libplasma, KPackage, KConfig and standard C++ runtime; engine and KDE adapter are linked statically. No systemd units or login hooks are supplied.

Tests include injected read-transport mocks for observer behavior and a separate real D-Bus mock process on a private bus. If the environment disallows socket binding, only the latter test is explicitly skipped (exit 77); this does not certify real-session operation.

R2 default resolver (Plasma 6.8.2): `--list-sources --json` preserves the R1
fields and adds resolution_status, Plasma theme, default wallpaper, Look-and-Feel
override, package origin/path, palette rule, candidates, variant and selected_asset.
An empty Image resolves through KDE KPackage: Look-and-Feel defaults, then
Plasma::Theme::defaultWallpaperTheme(), then Next. XDG lookup honors user overrides.
The size score is Plasma's aspect-ratio difference * 25000 plus width difference
(with a double penalty for upscaling), independently for light and dark folders.
DynamicMode is only a UI preference for SingleImage; URL fragments control the mode.
A missing dark asset falls back to light. Day/night state is not guessed.

The D-Bus geometry is logical. The renderer's devicePixelRatio, initialization,
transitions and actual MediaProxy modelImage are not available from this contract.
Thus a default result is a candidate, never runtime verified, and observation
refuses automatic generation. A logical-size candidate and all alternatives are
reported; it is not an assertion about compositor output. No theme color enters
the Monet pipeline: the palette is consulted only to choose a wallpaper variant.

Explicit laboratory generation from a chosen candidate:

```
monet-kde-wallpaper --image /path/to/candidate.png --candidate-source --output /tmp/monet-lab --json
monet-kde-wallpaper --observe --screen 0 --observe-seconds 15 --output /tmp/monet-observe --json
```

`--candidate-source` marks the metadata as explicit_candidate with runtime_verified
false. `--observe-seconds` bounds the opt-in observer to 1..300 seconds. FillMode,
logical geometry and source dimensions remain separate: Monet quantizes the source
image, not a screenshot, scaled preview or simulated crop.


Runtime integration R1 (package revision 3): source_status is EXPLICIT_LOCAL for
an eligible configured local PNG/JPEG, CONFIGURED_CANDIDATE for a reconstructed
default, AMBIGUOUS for indeterminate/missing sources, and UNSUPPORTED otherwise.
VERIFIED_RUNTIME is reserved: this adapter has no supported interface that can
establish it. A configuration read is distinct from MediaProxy.modelImage and
from ImageStackView's current/pending rendered items. Full snapshot decoding is
required before an EXPLICIT_LOCAL generation is published.

The observer emits event receipts (origin and sequence), source_state changes,
errors, unchanged results and completed generations. Generation metadata contains
the source status, evidence origin, screen/activity/containment, source SHA-256,
generation_event and generation ID. Geometry and complete source state participate
in deduplication; matching bytes alone do not erase identity changes. Receipts of
duplicate signals remain visible without publishing another generation. File and
configuration watchers also remain active for candidates and unavailable sources.
The 30-second reconciliation detects observable configuration/geometry/variant
changes without assuming wallpaperChanged covers MediaProxy's internal changes.
No screenshot or QML/memory introspection is used. All writes use the existing
atomic laboratory publisher, never desktop activation.

To retain Plasma provenance in an explicit candidate generation, save one source
object from --list-sources JSON, then pass it with --source-record:

```
monet-kde-wallpaper --image /path/to/candidate.png --candidate-source --source-record /tmp/source.json --output /tmp/monet-lab --json
```

The chosen file must match the selected asset or one listed candidate. This
preserves the evidence snapshot and marks the request as explicit; it never
upgrades it to VERIFIED_RUNTIME. Without a source record, manual image metadata
reports null screen/activity/containment instead of inventing Plasma identity.

The defaults regression test owns an activation-free private D-Bus daemon with
bounded startup and cleanup, independent of an unavailable or slow user bus.
This replaces reliance on the inherited bus that caused R2 defaults timeouts.

R4 publishes receipt.json version 2 inside each staged generation. It binds exact
metadata/scheme bytes with SHA-256, Monet parameters and source/event provenance.
The receipt is an integrity envelope, not a signature. See
specs/generation-receipt-v2.md in the source workspace. Existing generation
folders are immutable: use a fresh output root when migrating R1 publications.

## R7.2 KDE wallpaper package candidates

`--resolve-package` inspects an explicit local `Wallpaper/Images` KPackage without
publishing colors or changing Plasma. Supply the physical wallpaper target
(logical item size multiplied by that item's DPR), not an assumed screen size:

```sh
monet-kde-wallpaper --resolve-package 'file:///usr/share/wallpapers/Next/#light' \
  --target-width 2560 --target-height 1600 --package-dynamic-mode 3
```

The JSON keeps `configured_image` separate from `selected_asset`, records package
Id/Name, the filename-based KDE score, actual raster header dimensions, requested
and resolved variants, and observability limits. `--package-palette light|dark`
can supply caller evidence for a fragment-free automatic candidate; this is
independent of the generated Monet scheme. It does not attest Plasma's palette.
The fragment, rather than the recorded `DynamicMode`, controls SingleImage.
The real KDE enum is 0 Automatic, 1 DayNight, 2 AlwaysDark, 3 AlwaysLight.

The package path may be a symlink; its canonical directory bounds all metadata
and asset paths. Internal symlinks are accepted; escaping symlinks, remote/query
URIs, unknown fragments, invalid identity, absent physical targets, oversized
metadata and unsupported selected images are rejected. Resolution checks static
PNG/JPEG headers and R7.1 limits. Full container/decode validation remains in the
unchanged generation pipeline. No recursive search or first-file fallback is
used. A missing requested dark image is rejected explicitly, even though KDE may
fall back to light.

**Live package observation remains UNSUPPORTED.** The existing Plasma D-Bus
contract exposes neither MediaProxy's physical target nor DayNightSnapshot's
bottom/top/blendFactor or image readiness. `#day-night` lists both file candidates
when a target is supplied but never claims a single resolved raster. Changing
only DynamicMode leaves a SingleImage fragment unchanged. Isolated file
selection tests are not certification of desktop transitions. Package resolution
never enables automatic generation. Existing explicit candidate generation can
be used deliberately with `--image`, `--candidate-source`, and `--source-record`.

The optional `wallpaper_kde_selection_tests` executable compares against the
installed KDE QML MediaProxy and ImageBackend. Run it only with isolated XDG
locations and an activation-free private D-Bus. It requires qt6-declarative and
plasma-workspace with the matching plugin and a readable Next package; these are
validation requirements, not new publisher runtime dependencies. R7.2 is a
resolver candidate, not certification of live Hanabi Day/Night support.

KPluginMetaData validation uses KF6 CoreAddons, explicitly linked and declared
as the adapter's kcoreaddons runtime dependency. The color engine has no new
KDE dependency.
