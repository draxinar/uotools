#!/bin/bash
#
# itemres-test.sh: test itemres.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/files.sh
. ../scripts/files.sh
../scripts/testdata.sh rundir || exit 1

usage='usage: itemres -d itemres.mul
       itemres -e [in.txt]'
fails 2 "$usage" ./itemres
fails 2 "$usage" ./itemres a
fails 2 "$usage" ./itemres -d
fails 2 "$usage" ./itemres -d a b
fails 2 "$usage" ./itemres -e a b
fails 2 "$usage" ./itemres -d -e a
fails 2 "./itemres: invalid option -- 'x'"$'\n'"$usage" ./itemres -x

itemres 0x0C95 '61 3 15 1 15' '20 3 50 5 50' '101 255 -1 2147483647 0'
rows='0x0C95 61 3 15 1 15
0x0C95 20 3 50 5 50
0x0C95 101 255 -1 2147483647 0'
prints "$rows" ./itemres -d "$tmp/itemres.mul"
echo "$rows" >"$tmp/in.txt"
./itemres -e "$tmp/in.txt" >"$tmp/out.mul"
same encode "$tmp/out.mul" "$tmp/itemres.mul"

# Only the lines of one type have an order. Text can have remarks.
{
	printf '0x3FFF 1 2 3 4 5\r\n\n  # last\n'
	echo "${rows//0x0C95/ 3221$'\t'}"
	echo '0 0 7 0 0 0'
} | ./itemres -e >"$tmp/out.mul"
prints $'0x0000 0 7 0 0 0\n'"$rows"$'\n0x3FFF 1 2 3 4 5' \
	./itemres -d "$tmp/out.mul"
: | ./itemres -e >"$tmp/out.mul"
is 'no lines' "$(tr -d '\0' <"$tmp/out.mul" | wc -c) $(
	)$(stat -c %s "$tmp/out.mul")" '0 65536'

want='want a type, a resource, its kind and three amounts'
for line in x 0x0C95 '0x0C95 1 2 3 4' '0x0C95 1 2 3 4 5 6' '-1 1 2 3 4 5' \
	'0x4000 1 2 3 4 5' '1 -1 2 3 4 5' '1 102 2 3 4 5' '1 1 -1 3 4 5' \
	'1 1 256 3 4 5' '1 1 2 2147483648 4 5' '1 1 2 3 x 5' '1 1 2 3 4 5x'; do
	printf '# a\n%s\n' "$line" >"$tmp/in.txt"
	fails 1 "itemres: $tmp/in.txt:2: $want" ./itemres -e "$tmp/in.txt"
done
fails 1 "itemres: standard input:1: $want" ./itemres -e <<<x

# A file can have numbers that the server has no place for.
itemres 0x0C95 '65535 3 50 5 50'
prints '0x0C95 65535 3 50 5 50' ./itemres -d "$tmp/itemres.mul"

for size in 0 3 65535 65568; do
	head -c $size "$tmp/itemres.mul" >"$tmp/cut"
	fails 1 "itemres: $tmp/cut: the file is cut off" ./itemres -d "$tmp/cut"
done
{ cat "$tmp/itemres.mul"; echo; } >"$tmp/long"
fails 1 "itemres: $tmp/long: 1 bytes after the last type" \
	./itemres -d "$tmp/long"
at=$((0x0C95 * 4 + 4))
for byte in $((at + 13)) $((at + 28)) $((at + 31)); do
	cp "$tmp/itemres.mul" "$tmp/odd"
	printf x | dd of="$tmp/odd" bs=1 seek=$byte conv=notrunc status=none
	fails 1 "itemres: $tmp/odd: type 0x0C95: want 0 in the bytes that $(
		)the server skips" ./itemres -d "$tmp/odd"
done
fails 1 "itemres: cannot open $tmp/none: No such file or directory" \
	./itemres -d "$tmp/none"
fails 1 "itemres: cannot open $tmp/none: No such file or directory" \
	./itemres -e "$tmp/none"
fails 1 "itemres: cannot read $tmp: Is a directory" ./itemres -e "$tmp"
fails 1 'itemres: cannot write standard output: No space left on device' \
	full ./itemres -d "$tmp/itemres.mul"
fails 1 'itemres: cannot write standard output: No space left on device' \
	full ./itemres -e /dev/null

real=../testdata/rundir/itemres.mul
./itemres -d $real >"$tmp/real.txt"
is real "$(wc -l <"$tmp/real.txt") $(grep '^0x0D94' "$tmp/real.txt")" \
	'3539 0x0D94 61 3 15 1 15'
./itemres -e "$tmp/real.txt" >"$tmp/out.mul"
same 'real file' "$tmp/out.mul" $real

finish itemres
