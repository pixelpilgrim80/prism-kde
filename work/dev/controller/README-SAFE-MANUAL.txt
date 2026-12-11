SAFE_MANUAL — private Classic Light/Dark export
monet-kde-theme-controller --export-private --generation PATH/current.json
Use KDE Colors to import the desired exported .colors and select it manually.
--revoke-export ends the previous private export epoch; historical exports
are preserved. Failed holds require review of journal and output; do not
remove a failed journal or old schemes automatically.

OUTPUT R2 — one existing translation/writing responsibility, no new daemon:
1. Generate R1 adapter artifacts in a private working directory with
   monet_kde_generate --seed 4285F4 --output /YOUR/PRIVATE/ADAPTER/DIR
2. monet-kde-theme-controller --output-r2-export --adapter-dir /YOUR/PRIVATE/ADAPTER/DIR
The Controller validates the complete Light/Dark .colors, 172 mapping rows per
mode and their RGB provenance before passing the UNCHANGED bytes to its
existing guarded private writer. It neither installs KDE color schemes nor
selects a desktop scheme; SAFE_MANUAL remains mandatory.
