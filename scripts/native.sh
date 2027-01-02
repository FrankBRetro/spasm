#!/bin/sh
# native.sh - puts the version for this computer's own processor behind a SpIDE project's program for the 68000: see docs/NATIVE.md
#   sh native.sh NATIVE SPASM NAME.PRJ PROGRAM
# NATIVE: the folder native of SpriNTtoMac, whose spide/build.sh does the work. SPASM: spasm's folder, with bin/spform and lib.
# Copyright (c) 2027 Francis C Bullen. MIT licence.
set -e
[ $# -eq 4 ] || { sed -n 2,5p "$0"; exit 1; }
[ -f "$1/spide/build.sh" ] || { echo "error: $1/spide/build.sh is not there. It belongs to SpriNTtoMac"; exit 1; }
[ -x "$2/bin/spform" ] || { echo "error: $2/bin/spform is not there: make tools, in spasm's folder"; exit 1; }
T=$(mktemp -d "${TMPDIR:-/tmp}/spide-native.XXXXXX"); N=$(basename "$4")
trap 'rm -rf "${T:?}"' EXIT
mkdir "$T/old"; cp "$4" "$T/old/$N"             # the program itself is only changed when all has gone well
SPASM=$2 sh "$1/spide/build.sh" -6 "$T/old/$N" "$T/$N" "$3"
cat "$T/$N" >"$4"
