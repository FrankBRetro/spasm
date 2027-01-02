#!/bin/sh
# native.sh - the version of a SpIDE project for this computer's own processor: see docs/NATIVE.md
#   sh native.sh NCC.SH LIB PROJECT_FOLDER/ 68K.PRG OUT.PRG [options for the compiler]
# NCC.SH: SpriNTtoMac/native/ncc.sh. LIB: SpIDE's folder LIB. 68K.PRG: what spcc and spasm have made; OUT.PRG gets it with the native
# version behind it, and may be the same file. spform -native, or SpIDE, has written FORMS.C and NATIVE.TXT into the project's folder.
# Copyright (c) 2027 Francis C Bullen. MIT licence.
set -e
[ $# -ge 5 ] || { sed -n 2,6p "$0"; exit 1; }
NCC=$1; LIB=${2%/}; PRJ=${3%/}; OLD=$4; OUT=$5; shift 5
CC=${CC:-cc}
[ -f "$NCC" ] || { echo "error: $NCC is not there. It belongs to SpriNTtoMac"; exit 1; }
LIST=$PRJ/NATIVE.TXT
[ -f "$LIST" ] || { echo "error: NATIVE.TXT is missing: the project has to be built by SpIDE or spform first"; exit 1; }
B=${TMPDIR:-/tmp}/spide-native-$(id -u)-$(uname -s)-$(uname -m); mkdir -p "$B"
F="-std=gnu99 -O2 -D__SPRINT64__ -DNV_GEM_H -Wall -Wno-unknown-warning-option -Wno-misleading-indentation -Wno-parentheses -Wno-dangling-else -Wno-unused -Wno-multistatement-macros -Wno-char-subscripts -Wno-missing-braces -Wno-comment"
[ "$(uname -s)" = Darwin ] && F="$F -mmacosx-version-min=12.0"
# the headers that the computer has itself, and the library's files that only an Atari or a PC needs
SYSTEM=" assert basepage cookie ctype dirent errno falcon fcntl float limits math mintbind osbind port portdefs portform setjmp signal stat stdarg stdbool stddef stdint stdio stdlib string strings support time types unistd utime wait "
WITHOUT=" basform basfp basic baseasy basstart blit ctype dbg fp fpconv full math port portform portlib rxsport stdio stdlib string "
SUM=$(cat "$LIB"/*.[cChH] "$0" 2>/dev/null | cksum; $CC --version | head -1)
if [ "$SUM" != "$(cat "$B/sum" 2>/dev/null)" ]; then
	rm -rf "${B:?}/inc" "${B:?}/src" "${B:?}/o"; mkdir -p "$B/inc" "$B/src" "$B/o"; rm -f "$B/libspide.a"
	for f in "$LIB"/*.[cChH]; do            # on an Atari's drive their names are capitals
		n=$(basename "$f" | tr A-Z a-z); s=" ${n%.*} "
		case $n in
		*.h) case $SYSTEM in *"$s"*) ;; *) cp "$f" "$B/inc/$n" ;; esac ;;
		*.c) case $WITHOUT in *"$s"*) ;; *) cp "$f" "$B/src/$n" ;; esac ;;
		esac
	done
	for f in "$B"/src/*.c; do
		n=$(basename "$f" .c); $CC $F -w -I"$B/inc" -include "$B/inc/native.h" -c "$f" -o "$B/o/$n.o"
	done
	ar rc "$B/libspide.a" "$B"/o/*.o; ranlib "$B/libspide.a"
	echo "$SUM" >"$B/sum"
fi
# the project's own headers, whether a program asks for FORMS.H or forms.h
rm -rf "${B:?}/own"; mkdir -p "$B/own"
for f in "$PRJ"/*.[hH]; do
	[ -f "$f" ] || continue
	n=$(basename "$f"); p=$(cd "$PRJ" && pwd)/$n
	for l in "$(echo "$n" | tr A-Z a-z)" "$(echo "$n" | tr a-z A-Z)"; do [ -e "$B/own/$l" ] || ln -s "$p" "$B/own/$l"; done
done
n=$(basename "$OUT" | tr a-z A-Z); echo "const char _prog_name[] = \"${n%.*}\";" >"$B/name.c"      # what its settings' file is called
KIND=; set -- "$@" $F -Wno-pointer-sign -I"$B/inc" -I"$B/own" -include "$B/inc/native.h" -include "$B/inc/gem.h" -x c "$B/name.c"
while IFS= read -r f; do
	f=$(printf %s "$f" | tr -d '\r')
	if [ -z "$KIND" ]; then KIND=$f
	elif [ -n "$f" ]; then
		[ -f "$PRJ/$f" ] || { echo "error: $f is not there"; exit 1; }
		set -- "$@" "$PRJ/$f"
	fi
done <"$LIST"
TMP=$B/out.$$.prg; case $OUT in *.[tT][oO][sS]|*.[tT][tT][pP]) TMP=$B/out.$$.ttp ;; esac
trap 'rm -f "$TMP" "$TMP.bin"' EXIT
CC=$CC sh "$NCC" -6 "$OLD" "$TMP" "$@" -x none "$B/libspide.a"
cat "$TMP" >"$OUT"
