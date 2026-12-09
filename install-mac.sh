#!/bin/bash
# EXCLA AUDIO for Mac: installs every EXCLA plugin (Audio Units for Logic Pro and GarageBand, VST3 for FL Studio,
# Ableton Live, Studio One, Reaper and the rest) from the latest release. Paste this line into Terminal:
#
#   curl -fsSL https://raw.githubusercontent.com/prodsikbay/excla-tune/main/install-mac.sh | bash
#
# Why this needs no Apple approval: macOS flags files a web browser downloads ("quarantine"), and Logic refuses
# flagged plugins that aren't notarised by Apple. Files fetched with curl are never flagged, so the plugins load
# straight away. Same files as the .pkg installer in the release.
set -euo pipefail

ZIP_URL="https://github.com/prodsikbay/excla-tune/releases/latest/download/EXCLA-AUDIO-mac.zip"
DEST="/Library/Audio/Plug-Ins"

[ "$(uname -s)" = "Darwin" ] || { echo "This installer is for macOS. On Windows, copy the .vst3 folders into C:\\Program Files\\Common Files\\VST3."; exit 1; }

TMP="$(mktemp -d /tmp/excla.XXXXXX)"
trap 'rm -rf "$TMP"' EXIT

echo "==> Downloading EXCLA AUDIO (about 460 MB)"
curl -fL --progress-bar --retry 3 -o "$TMP/excla.zip" "$ZIP_URL"

echo "==> Unpacking"
ditto -x -k "$TMP/excla.zip" "$TMP/zip"
PKG="$(find "$TMP/zip" -maxdepth 3 -name '*.pkg' -print -quit)"
[ -n "$PKG" ] || { echo "The download has no installer in it. Try again in a few minutes."; exit 1; }
pkgutil --expand-full "$PKG" "$TMP/pkg" > /dev/null
SRC="$(find "$TMP/pkg" -type d -path '*/Payload/Library/Audio/Plug-Ins' -print -quit)"
[ -n "$SRC" ] || { echo "Couldn't read the installer. Try again in a few minutes."; exit 1; }

echo "==> Installing into $DEST"
echo "    macOS will ask for the password you use to log in to this Mac (nothing shows while you type)."
sudo -v
shopt -s nullglob
n_au=0; n_vst3=0
for kind in Components VST3; do
    sudo mkdir -p "$DEST/$kind"
    for b in "$SRC/$kind"/EXCLA*; do
        name="$(basename "$b")"
        [ -n "$name" ] || continue
        # replace older copies, here and in this user's own plug-in folder, so the DAW sees one version
        sudo rm -rf "$DEST/$kind/$name" "$HOME/Library/Audio/Plug-Ins/$kind/$name"
        sudo ditto "$b" "$DEST/$kind/$name"
        sudo xattr -dr com.apple.quarantine "$DEST/$kind/$name" 2> /dev/null || true
        if [ "$kind" = Components ]; then n_au=$((n_au + 1)); else n_vst3=$((n_vst3 + 1)); fi
    done
done

# make macOS pick up the new Audio Units now rather than at the next log in
killall -9 AudioComponentRegistrar 2> /dev/null || true

echo
echo "Done: $n_au Audio Units and $n_vst3 VST3 plugins installed."
echo "Restart Logic Pro (or your DAW). In Logic they are under Audio Units > EXCLA AUDIO."
