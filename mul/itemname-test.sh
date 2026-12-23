#!/bin/bash
#
# itemname-test.sh: test itemname.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/files.sh
. ../scripts/files.sh
../scripts/testdata.sh rundir || exit 1

usage='usage: itemname tiledata.mul'
fails 2 "$usage" ./itemname
fails 2 "$usage" ./itemname a b
fails 2 "./itemname: invalid option -- 'x'"$'\n'"$usage" ./itemname -x

# A name has up to 20 characters, and a type can be without one. What follows
# the zero at the end of a name is left from an older one.
tile 0 0 0 unused
tile 0x0E42 0 0 'chest%s%'
tile 0x3FFE 0 0 'twenty characters 20'
tile 0x3FFF 255 0 ''
printf 'ax\0e wall' | dd of="$tmp/tiledata.mul" bs=1 conv=notrunc status=none \
	seek=$((428032 + 4 + 31 * 37 + 17))
names=$'0x0000\tunused
0x001F\tax
0x0E42\tchest%s%
0x3FFE\ttwenty characters 20'
prints "$names" ./itemname "$tmp/tiledata.mul"

# Later clients have more groups of 32 types.
head -c 1188 /dev/zero >>"$tmp/tiledata.mul"
printf new | dd of="$tmp/tiledata.mul" bs=1 conv=notrunc status=none \
	seek=$((428032 + 512 * 1188 + 4 + 17))
prints "$names"$'\n0x4000\tnew' ./itemname "$tmp/tiledata.mul"

for size in 0 1036287 1036289 1037475; do
	head -c $size "$tmp/tiledata.mul" >"$tmp/cut"
	fails 1 "itemname: $tmp/cut: $size bytes are the wrong size" \
		./itemname "$tmp/cut"
done

# From 7.0.9.0 on, the flags of a type take 8 bytes. So there are 512 groups of
# 964 bytes, and then groups of 1316.
{
	head -c $((512 * 964 + 4 + 8 + 13)) /dev/zero
	printf '%-41s%-41s' first second | tr ' ' '\0'
	head -c $((512 * 1316 - 4 - 8 - 13 - 82)) /dev/zero
} >"$tmp/wide"
prints $'0x0000\tfirst\n0x0001\tsecond' ./itemname "$tmp/wide"
for size in 1167359 1167361; do
	{ cat "$tmp/wide" && echo; } | head -c $size >"$tmp/cut"
	fails 1 "itemname: $tmp/cut: $size bytes are the wrong size" \
		./itemname "$tmp/cut"
done
fails 1 "itemname: cannot open $tmp/none: No such file or directory" \
	./itemname "$tmp/none"
fails 1 'itemname: cannot write standard output: No space left on device' \
	full ./itemname "$tmp/tiledata.mul"

./itemname ../testdata/rundir/tiledata.mul >"$tmp/real"
is real "$(wc -l <"$tmp/real") $(grep -c 'wooden chest' "$tmp/real")" '8826 2'

finish itemname
