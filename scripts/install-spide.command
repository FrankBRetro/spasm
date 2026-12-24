#!/bin/sh
# Copyright (c) 2026 Francis C Bullen. MIT licence, see LICENSE.
# Installs SpIDE, its tools and library into APPS/SPIDE on a Hatari GEMDOS drive, with the widget demo beside them.
#   scripts/install-spide.command [DRIVE]       DRIVE: the folder that is C: (default: ST-MTOS)
# Run it again to update: the programs and the library are replaced; projects are left alone, the demo's too.
set -e
DRIVE=${1:-$HOME/bin/emulator/Atari/Drives/ST-MTOS}
TOP=$(cd "$(dirname "$0")/.." && pwd)
DEST=$DRIVE/APPS/SPIDE
[ -d "$DRIVE" ] || { echo "There is no drive folder $DRIVE"; exit 1; }
for f in SPIDE.PRG SPASM.TTP SPCC.TTP SPIDE.TXT LICENSE LIB/FORM.H; do
    [ -f "$TOP/atari/$f" ] || { echo "atari/$f is missing: run make first"; exit 1; }
done
mkdir -p "$DEST/LIB"
for f in SPIDE.PRG SPASM.TTP SPCC.TTP SPIDE.TXT LICENSE; do cp "$TOP/atari/$f" "$DEST/$f"; done
cp "$TOP"/atari/LIB/* "$DEST/LIB/"
# the examples; those that are there already may have been changed, so they stay
for e in calc clock calendar desktop; do
    E="$DEST/$(echo $e | tr a-z A-Z)"
    [ -d "$E" ] || { mkdir "$E"; cp "$TOP/examples/$e"/* "$E/"; }
done
# for testing with STREX, always the newest: RX C:\APPS\SPIDE\TEST\SPTEST.REX
mkdir -p "$DEST/TEST"
for f in WIDGET.PRJ WIDGET.C MAIN.FRM ASK.FRM; do cp "$TOP/tests/gui/widgets/$f" "$DEST/TEST/$f"; done
awk '{ printf "%s\r\n", $0 }' "$TOP/tests/strex/SPTEST.REX" > "$DEST/TEST/SPTEST.REX"
if [ -d "$DEST/WIDGETS" ]; then echo "Kept the WIDGETS project that is already there."; else
    mkdir "$DEST/WIDGETS"
    for f in WIDGET.PRJ WIDGET.C MAIN.FRM ASK.FRM; do cp "$TOP/tests/gui/widgets/$f" "$DEST/WIDGETS/$f"; done
fi
echo "Installed in $DEST"
echo "On the Atari: C:\\APPS\\SPIDE\\SPIDE.PRG"
