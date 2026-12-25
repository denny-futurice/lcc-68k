#!/bin/sh
# Generate compile_commands.json for clangd (no bear needed).
# usage: m68k-scripts/gen-ccdb.sh   (run from anywhere; BUILDDIR defaults to /tmp/lccb)
# Generated sources (dagcheck.c, m68k.c, ...) are found via -I$BUILDDIR once built.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
bdir=${LCCB:-/tmp/lccb}
out=$root/compile_commands.json
flags="-std=gnu89 -g -w -I$root/src -I$root/cpp -I$root/lburg -I$bdir"
first=1
printf '[\n' > "$out"
for f in "$root"/src/*.c "$root"/cpp/*.c "$root"/lburg/*.c "$root"/etc/*.c; do
	[ -f "$f" ] || continue
	[ $first -eq 1 ] || printf ',\n' >> "$out"
	first=0
	printf '  {"directory": "%s", "file": "%s", "command": "cc %s -c %s"}' \
		"$root" "$f" "$flags" "$f" >> "$out"
done
printf '\n]\n' >> "$out"
echo "wrote $out"
