#!/bin/sh
# Copyright (c) 2026 Francis C Bullen. MIT licence, see LICENSE.
# Starts Hatari with the MultiTOS drive that SpIDE was installed on. Then open C:\APPS\SPIDE\SPIDE.PRG.
#   scripts/run-spide.command [mono|rgb] [DRIVE]        mono: 640 x 400 (default); rgb: 640 x 200 in 4 colours
# TOS=file, CLOCK=8|16|32 (MHz, default 32) and MEM=megabytes in the environment change the ROM, the speed and the
# memory. 14 MB is the default because MultiTOS did not start with 4 MB here (a MiNT bug).
MONITOR=${1:-mono}
DRIVE=${2:-$HOME/bin/emulator/Atari/Drives/ST-MTOS}
TOS=${TOS:-$HOME/bin/emulator/Atari/ROMS/tos206uk.img}
APP=${HATARI:-/Applications/Hatari.app}
case $MONITOR in mono|rgb) ;; *) echo "The monitor is mono or rgb"; exit 1;; esac
[ -f "$DRIVE/APPS/SPIDE/SPIDE.PRG" ] || { echo "SpIDE is not on $DRIVE: run install-spide.command first"; exit 1; }
[ -f "$TOS" ] || { echo "There is no TOS image $TOS"; exit 1; }
BIN=$APP/Contents/MacOS/$(defaults read "$APP/Contents/Info" CFBundleExecutable 2>/dev/null || echo Hatari)
[ -x "$BIN" ] || { echo "Hatari was not found: $BIN"; exit 1; }
# no floppy or disk images from the usual settings, so that it starts from this drive; those settings are not changed
CFG=${TMPDIR:-/tmp}/spide-hatari.cfg
cat > "$CFG" <<'C'
[Floppy]
szDiskAFileName = 
szDiskBFileName = 
[HardDisk]
bBootFromHardDisk = TRUE
nWriteProtection = 0
[ACSI]
bUseDevice0 = FALSE
[SCSI]
bUseDevice0 = FALSE
[IDE]
bUseDevice0 = FALSE
bUseDevice1 = FALSE
C
exec "$BIN" --configfile "$CFG" --machine ste --cpuclock "${CLOCK:-32}" --memsize "${MEM:-14}" --tos "$TOS" \
    --monitor "$MONITOR" --harddrive "$DRIVE" --window
