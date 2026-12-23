# shellcheck shell=bash
# files.sh: check.sh, small data files of a server in $tmp, and lines, for the
# suites of the tools that read them.

# shellcheck source=scripts/check.sh
. ../scripts/check.sh

# tile type flags weight name [height]: set the record of a type in
# tiledata.mul. ../lib/tiledata.c tells of its format.
tile() {
	local items=$((512 * (4 + 32 * 26))) size=$((4 + 32 * 37))
	local group=$(($1 / 32)) at

	at=$((items + group * size + 4 + $1 % 32 * 37))
	truncate -s $((items + 512 * size)) "$tmp/tiledata.mul"
	{
		le32 "$2" "$3" 0 0 "${5:-0}" | head -c 17
		printf %s "$4"
	} | dd of="$tmp/tiledata.mul" bs=1 seek="$at" conv=notrunc status=none
}

# itemres type 'id kind max growth amount' ...: write an itemres.mul in which
# one type has resources.
itemres() {
	local type=$1 r id kind max growth amount

	shift
	{
		head -c $((type * 4)) /dev/zero
		le32 $#
		for r; do
			read -r id kind max growth amount <<<"$r"
			le32 "$max" "$growth" "$amount"
			le32 "$kind" | head -c 1
			head -c 16 /dev/zero
			le32 "$id"
		done
		head -c $(((0x3FFF - type) * 4)) /dev/zero
	} >"$tmp/itemres.mul"
}

# cliloc 'number text' ...: write a cliloc.enu.
cliloc() {
	local LC_ALL=C m text

	{
		le32 2
		printf '\1\0'
		for m; do
			text=${m#* }
			le32 "${m%% *}"
			printf '\0'
			le32 ${#text} | head -c 2
			printf %s "$text"
		done
	} >"$tmp/cliloc.enu"
}

# The first place of the map, and its size in blocks.
mapx=0
mapy=0
columns=768
rows=512

# blockat x y: the number of the block that a place is in.
blockat() {
	local column=$((($1 - mapx) / 8))

	echo $((column * rows + ($2 - mapy) / 8))
}

# ground x y z [type]: set the ground at a place in map0.mul, which has height 0
# and type 0 elsewhere.
ground() {
	local at

	at=$(($(blockat "$1" "$2") * 196 + ($2 % 8 * 8 + $1 % 8) * 3 + 4))
	truncate -s $((columns * rows * 196)) "$tmp/map0.mul"
	le32 $((${4:-0} | ($3 & 0xFF) << 16)) | head -c 3 |
		dd of="$tmp/map0.mul" bs=1 seek="$at" conv=notrunc status=none
}

# statics: write staidx0.mul and statics0.mul with the items on standard input,
# which has the type and the place of one on each line, and maybe a hue.
statics() {
	local at=0 b block=-1 hue len type x y z

	rm -f "$tmp/staidx0.mul"
	truncate -s $((columns * rows * 12)) "$tmp/staidx0.mul"
	while read -r type x y z hue; do
		echo "$(blockat "$x" "$y") $type $x $y $z ${hue:-0}"
	done | sort -s -n -k 1,1 | while read -r b type x y z hue; do
		[ "$b" = "$block" ] || len=0
		block=$b
		len=$((len + 7))
		at=$((at + 7))
		le32 $((at - len)) $len | dd of="$tmp/staidx0.mul" bs=1 \
			seek=$((b * 12)) conv=notrunc status=none
		le32 $((type | x % 8 << 16 | y % 8 << 24)) \
			$((z & 0xFF | hue << 8)) | head -c 7
	done >"$tmp/statics0.mul"
}

# lines: put each object of a world on a line.
lines() {
	awk '
		/^(total|block|end|cloc=)/ || !NF { next }
		/^@=/ { if (n++) print s; s = $0; next }
		{ s = s " " $0 }
		END { if (n) print s }'
}
