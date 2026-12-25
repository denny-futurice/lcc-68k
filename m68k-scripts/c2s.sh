#!/bin/sh
# Local dev loop for the m68k backend: .c -> cpp -> rcc -> as -> objdump.
# usage: m68k-scripts/c2s.sh [-t target] [-b builddir] [-I dir]... [-k] [-n] file.c
#   -t target    rcc target (default m68k/bsd; "symbolic" shows the dags)
#   -b builddir  where cpp/rcc live (default $LCCB or /tmp/lccb)
#   -I dir       extra include dir passed to cpp
#   -k           keep intermediate files in the work dir (printed at the end)
#   -n           stop after rcc (print assembly, do not assemble/disassemble)
# Env: AS, OBJDUMP override the tools; defaults are the m68k-linux-gnu ones.
set -u

target=m68k/bsd
bdir=${LCCB:-/tmp/lccb}
incs=
keep=0
noasm=0
AS=${AS:-m68k-linux-gnu-as}
OBJDUMP=${OBJDUMP:-m68k-linux-gnu-objdump}

while getopts t:b:I:kn opt; do
	case $opt in
	t) target=$OPTARG ;;
	b) bdir=$OPTARG ;;
	I) incs="$incs -I$OPTARG" ;;
	k) keep=1 ;;
	n) noasm=1 ;;
	*) sed -n '2,9p' "$0"; exit 2 ;;
	esac
done
shift $((OPTIND-1))
[ $# -eq 1 ] || { sed -n '2,9p' "$0"; exit 2; }
src=$1

for t in cpp rcc; do
	[ -x "$bdir/$t" ] || { echo "$bdir/$t missing: build lcc first (see docs/tasks.md S1)" >&2; exit 1; }
done

work=$(mktemp -d "${TMPDIR:-/tmp}/c2s.XXXXXX") || exit 1
[ $keep -eq 1 ] || trap 'rm -rf "$work"' EXIT

base=$(basename "$src" .c)
# lcc's own cpp understands the same flags the lcc driver passes it
"$bdir/cpp" -D__STDC__=1 -D__m68k__=1 $incs "$src" "$work/$base.i" || { echo "cpp failed" >&2; exit 1; }
"$bdir/rcc" -target="$target" "$work/$base.i" "$work/$base.s" || { echo "rcc failed" >&2; exit 1; }

if [ $noasm -eq 1 ] || [ "$target" = symbolic ]; then
	cat "$work/$base.s"
else
	"$AS" -mcpu=68030 -m68881 -o "$work/$base.o" "$work/$base.s" || { echo "as failed (kept $work)" >&2; trap - EXIT; exit 1; }
	"$OBJDUMP" -d -r "$work/$base.o"
fi
[ $keep -eq 1 ] && echo "kept: $work" >&2
exit 0
