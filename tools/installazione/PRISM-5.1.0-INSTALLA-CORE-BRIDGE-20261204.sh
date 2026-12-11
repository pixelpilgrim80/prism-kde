#!/usr/bin/env bash
# PRISM 5.1.0: private, gated and reversible Core + Bridge pacman transaction.
set -Eeuo pipefail
umask 077
export LC_ALL=C

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd -P)"
CORE_NAME='prism-color-engine-5.1.0-1-x86_64.pkg.tar.zst'
BRIDGE_NAME='prism-kde-wallpaper-bridge-5.1.0-1-x86_64.pkg.tar.zst'
OLD_CORE='prism-color-engine-5.1rc-1-x86_64.pkg.tar.zst'
OLD_BRIDGE='prism-kde-wallpaper-bridge-0.1.0rc2-1-x86_64.pkg.tar.zst'
CORE_SHA='4d52de957ac03829e080b924709bcfcd6864bcd2e5253171f35a63f8c96e4393'

[[ -d "$ROOT" ]] || { echo "STOP: progetto assente: $ROOT" >&2; exit 2; }
OUTPUT_ROOT="$ROOT/work/.build/scratch"
if [[ ! -d "$OUTPUT_ROOT" || "$(realpath -e -- "$OUTPUT_ROOT")" != "$OUTPUT_ROOT" || ! -w "$OUTPUT_ROOT" ]]; then
  echo 'STOP: configurare prima la build di sviluppo per predisporre work/.build/scratch' >&2
  exit 2
fi
DOSSIER="$(mktemp -d -- "$OUTPUT_ROOT/prism-install-preflight.XXXXXXXX")"
probe="$DOSSIER/WRITE-PROBE.txt"
printf 'PRISM install gate %s\n' "$(date -Is)" > "$probe"
(
  cd -- "$DOSSIER"
  sha256sum -- WRITE-PROBE.txt > WRITE-PROBE.txt.sha256
  sha256sum --strict -c --quiet WRITE-PROBE.txt.sha256
) || exit 2

stamp="$(date +%Y%m%dT%H%M%S)"
LOG="$DOSSIER/PREFLIGHT-$stamp.txt"
: > "$LOG"
record() { printf '%s\n' "$*" | tee -a "$LOG"; }
fail() { record "STOP: $*"; exit 3; }
finalize() {
  local status=$?
  trap - EXIT
  printf '\nExit status: %s\n' "$status" >> "$LOG"
  # Manifest includes only this invocation's reports; no overwriting historical receipts.
  (cd "$DOSSIER" && sha256sum "$(basename "$LOG")" > "$(basename "$LOG").sha256")
  printf '\nDossier: %s\n' "$DOSSIER"
  exit "$status"
}
trap finalize EXIT

record "===== PRISM 5.1.0 PRIVATE INSTALL PREFLIGHT — $(date -Is) ====="
record "HOST: $(hostname)"
record "USER: $(id -un)"
command -v pacman >/dev/null || fail 'pacman assente'
command -v bsdtar >/dev/null || fail 'bsdtar assente'
command -v sha256sum >/dev/null || fail 'sha256sum assente'
[[ "$(uname -m)" == x86_64 ]] || fail 'architettura differente da x86_64'

# Discover only real local files; never fetch or compile anything.
select_core() {
  local p digest
  local -a candidates=()
  while IFS= read -r -d '' p; do
    digest="$(sha256sum -- "$p" | cut -d' ' -f1)"
    if [[ "$digest" == "$CORE_SHA" ]]; then candidates+=("$p"); fi
  done < <(find "$ROOT" -type f -name "$CORE_NAME" -print0)
  ((${#candidates[@]})) || fail 'Core FINAL con SHA ufficiale non trovato'
  CORE="${candidates[0]}"
}
select_core
# Use the exact Bridge delivery recorded in the historical preflight receipt.
BRIDGE="$ROOT/archive/prism-kde-5.1.0-suite-release-20261204/artifacts/$BRIDGE_NAME"
BRIDGE_SHA='345bde57540fa4202db2cddb3919450bd2a8fbf91019a7ecdf49d305cd72df9e'
[[ -f "$BRIDGE" && ! -L "$BRIDGE" ]] || fail 'artefatto Bridge consegnato assente'
bridge_sha="$(sha256sum -- "$BRIDGE" | cut -d' ' -f1)"
[[ "$bridge_sha" == "$BRIDGE_SHA" ]] || fail 'mismatch Bridge consegnato'
record "CORE=$CORE"
record "BRIDGE=$BRIDGE"
record '===== SHA-256 pacchetti ====='
sha256sum -- "$CORE" "$BRIDGE" | tee -a "$LOG"
[[ "$(sha256sum -- "$CORE" | cut -d' ' -f1)" == "$CORE_SHA" ]] || fail 'mismatch Core'

# Require the Bridge hash to appear in an existing project build receipt/manifest.
found_receipt=0
while IFS= read -r -d '' receipt; do
  [[ "$receipt" == "$LOG" ]] && continue
  if grep -Fq -- "$bridge_sha" "$receipt" 2>/dev/null; then
    record "BRIDGE_BUILD_RECEIPT=$receipt"
    found_receipt=1
    break
  fi
done < <(find "$ROOT" -type f \( -name 'SHA256SUMS*' -o -name '*SHA256*.txt' -o -name '*MANIFEST*.txt' -o -name '*artifact*sha256*' \) -print0)
((found_receipt)) || fail 'Bridge non correlato a un manifesto SHA-256 del dossier: chiedere il receipt a Codex'

record '===== PACKAGE METADATA ====='
for spec in "${CORE}#prism-color-engine#5.1.0-1" "${BRIDGE}#prism-kde-wallpaper-bridge#5.1.0-1"; do
  path="${spec%%#*}"; rest="${spec#*#}"; name="${rest%%#*}"; version="${rest#*#}"
  meta="$(bsdtar -xOf "$path" .PKGINFO)" || fail "metadata illeggibili: $path"
  grep -Fxq "pkgname = $name" <<< "$meta" || fail "pkgname inatteso per $path"
  grep -Fxq "pkgver = $version" <<< "$meta" || fail "pkgver inatteso per $path"
  if bsdtar -tf "$path" | grep -Eq '(^|/)\.INSTALL$|^usr/share/libalpm/hooks/|^\./usr/share/libalpm/hooks/'; then
    fail "hook o script installazione inatteso in $path"
  fi
  record "$name $version — metadata OK, nessun install-script/hook incluso"
done
bridge_meta="$(bsdtar -xOf "$BRIDGE" .PKGINFO)"
grep -Fxq 'depend = prism-color-engine=5.1.0-1' <<< "$bridge_meta" || fail 'Bridge non lega esattamente il Core 5.1.0-1'

record '===== INSTALLED BEFORE ====='
pacman -Q prism-color-engine prism-kde-wallpaper-bridge | tee -a "$LOG" || fail 'Core/Bridge non installati'
installed_core="$(pacman -Q prism-color-engine | awk '{print $2}')"
installed_bridge="$(pacman -Q prism-kde-wallpaper-bridge | awk '{print $2}')"
[[ "$installed_core" == '5.1rc-1' && "$installed_bridge" == '0.1.0rc2-1' ]] || fail 'baseline diversa da quella certificata; nessun tentativo automatico'

# Verify an actual pair of local archives exists for a possible rollback.
locate_old() {
  local filename="$1" p
  while IFS= read -r -d '' p; do printf '%s\n' "$p"; return 0; done \
    < <(find "$ROOT" /var/cache/pacman/pkg -type f -name "$filename" -print0 2>/dev/null)
  return 1
}
old_core_path="$(locate_old "$OLD_CORE")" || fail 'archivio Core RC per rollback non trovato'
old_bridge_path="$(locate_old "$OLD_BRIDGE")" || fail 'archivio Bridge RC2 per rollback non trovato'
record "ROLLBACK_CORE=$old_core_path"
record "ROLLBACK_BRIDGE=$old_bridge_path"
sha256sum -- "$old_core_path" "$old_bridge_path" | tee -a "$LOG"

record '===== KDE READ-ONLY SNAPSHOT ====='
for conf in kdeglobals plasmarc kwinrc; do
  if [[ -f "$HOME/.config/$conf" ]]; then sha256sum -- "$HOME/.config/$conf" | tee -a "$LOG"; fi
done
if command -v kreadconfig6 >/dev/null; then
  record "ColorScheme=$(kreadconfig6 --file kdeglobals --group General --key ColorScheme)"
  record "PlasmaTheme=$(kreadconfig6 --file plasmarc --group Theme --key name)"
  record "KWinDecoration=$(kreadconfig6 --file kwinrc --group org.kde.kdecoration2 --key library)"
fi
if command -v systemctl >/dev/null; then
  for unit in monet-kde-static-follow.service monet-kde@0.service; do
    state="$(systemctl --user is-active "$unit" 2>/dev/null || :)"
    record "SERVICE $unit = ${state:-unavailable}"
  done
fi

record '===== PACMAN TRANSACTION PREFLIGHT (NO WRITES) ====='
pacman -U --print "$CORE" "$BRIDGE" 2>&1 | tee -a "$LOG" || fail 'pacman blocca la transazione: NON usare --nodeps'
record 'PREFLIGHT OK: Core e Bridge aggiornabili in una sola transazione.'

if [[ "${1:-}" != '--install' ]]; then
  record 'SOLO PREFLIGHT. Per installare: bash questo-script --install'
  exit 0
fi
if [[ ! -t 0 ]]; then fail 'installazione consentita solo in Konsole interattiva'; fi
printf '\nPer installare CORE FINAL + BRIDGE RC LIMITATA digita INSTALLA: '
read -r answer
[[ "$answer" == INSTALLA ]] || fail 'operazione annullata dall’utente'
record "===== INSTALLATION START $(date -Is) ====="
# One ALPM transaction, standard dependency and conflict checks; no --nodeps and no --noconfirm.
sudo pacman -U "$CORE" "$BRIDGE" || fail 'pacman installazione fallita: consultare /var/log/pacman.log'
record "===== INSTALLED AFTER $(date -Is) ====="
pacman -Q prism-color-engine prism-kde-wallpaper-bridge | tee -a "$LOG"
[[ "$(pacman -Q prism-color-engine | awk '{print $2}')" == '5.1.0-1' ]] || fail 'Core read-back non conforme'
[[ "$(pacman -Q prism-kde-wallpaper-bridge | awk '{print $2}')" == '5.1.0-1' ]] || fail 'Bridge read-back non conforme'
for conf in kdeglobals plasmarc kwinrc; do
  if [[ -f "$HOME/.config/$conf" ]]; then sha256sum -- "$HOME/.config/$conf" | tee -a "$LOG"; fi
done
record 'INSTALLATION OK: pacman ha aggiornato Core e Bridge. Nessun servizio KDE attivato da questo script.'
record "Rollback (solo su decisione esplicita): sudo pacman -U '$old_core_path' '$old_bridge_path'"
