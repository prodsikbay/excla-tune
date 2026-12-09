#!/bin/bash
# Builds the Windows download for customers: a zip holding "EXCLA Audio Music Plugin Series" with every VST3 plugin in
# "VST3 Plugins" and the install guide (docs/install-windows.html) printed to "How to Install (Windows).pdf".
#
#   tools/package-windows.sh <folder holding the .vst3 plugins> <output .zip>
#
# Needs Google Chrome (prints the guide), zip and curl. Brand fonts come from Resources/fonts, or are fetched from the
# same pinned sources CMakeLists.txt uses.
set -euo pipefail

[ $# -eq 2 ] || { echo "usage: $0 <folder with .vst3 plugins> <output.zip>"; exit 2; }
SRC="$(cd "$1" && pwd)"
OUT="$(cd "$(dirname "$2")" && pwd)/$(basename "$2")"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
CHROME="$(command -v google-chrome || command -v chromium || command -v chromium-browser || true)"
[ -n "$CHROME" ] || { echo "Google Chrome is needed to print the install guide"; exit 1; }

# ---- the guide's fonts
FONTS="$WORK/guide/fonts"
mkdir -p "$FONTS"
ARCHIVO=https://raw.githubusercontent.com/Omnibus-Type/Archivo/211127690e8ff106c36c935f7e5e697114cff103/fonts/ttf
for pair in ArchivoExpanded-BlackItalic:f71a468f9fd77c9e2a8f1a0dd898131fa3b69d6049a4ca8ca7184a1a629cd489 \
            ArchivoExpanded-SemiBold:477294342b225706dc0e52f2eaa0e2da2114ca38fb3131bf34466abbc9cdf9a0; do
    f="${pair%%:*}"; h="${pair#*:}"
    if [ -f "$ROOT/Resources/fonts/$f.ttf" ]; then cp "$ROOT/Resources/fonts/$f.ttf" "$FONTS/"
    else curl -fsSL -o "$FONTS/$f.ttf" "$ARCHIVO/$f.ttf"; fi
    echo "$h  $FONTS/$f.ttf" | sha256sum -c --quiet
done
for w in Regular Medium SemiBold Bold ExtraBold; do
    if [ -f "$ROOT/Resources/fonts/Inter-$w.ttf" ]; then cp "$ROOT/Resources/fonts/Inter-$w.ttf" "$FONTS/"; continue; fi
    if [ ! -f "$WORK/inter.zip" ]; then
        curl -fsSL -o "$WORK/inter.zip" https://github.com/rsms/inter/releases/download/v4.1/Inter-4.1.zip
        echo "9883fdd4a49d4fb66bd8177ba6625ef9a64aa45899767dde3d36aa425756b11e  $WORK/inter.zip" | sha256sum -c --quiet
        unzip -q "$WORK/inter.zip" 'extras/ttf/Inter-*.ttf' -d "$WORK/inter"
    fi
    cp "$WORK/inter/extras/ttf/Inter-$w.ttf" "$FONTS/"
done

# ---- print the guide
cp "$ROOT/docs/install-windows.html" "$WORK/guide/guide.html"
"$CHROME" --headless=new --no-sandbox --disable-gpu --no-pdf-header-footer --virtual-time-budget=5000 \
    --print-to-pdf="$WORK/guide/guide.pdf" "file://$WORK/guide/guide.html" > /dev/null 2>&1
[ -s "$WORK/guide/guide.pdf" ] || { echo "printing the install guide failed"; exit 1; }

# ---- assemble and zip
PKG="$WORK/EXCLA Audio Music Plugin Series"
mkdir -p "$PKG/VST3 Plugins"
cp "$WORK/guide/guide.pdf" "$PKG/How to Install (Windows).pdf"
n=0
for p in "$SRC"/*.vst3; do
    [ -d "$p" ] || continue
    cp -R "$p" "$PKG/VST3 Plugins/"
    n=$((n + 1))
done
[ "$n" -gt 0 ] || { echo "no .vst3 plugins in $SRC"; exit 1; }
rm -f "$OUT"
(cd "$WORK" && zip -qr -9 "$OUT" "EXCLA Audio Music Plugin Series")
echo "Packaged $n plugins and the install guide into $OUT ($(du -h "$OUT" | cut -f1))"
