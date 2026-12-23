# shellcheck shell=bash
# files.sh: check.sh, small data files of a server in $tmp, and lines, for the
# suites of the tools that read them.

# shellcheck source=scripts/check.sh
. ../scripts/check.sh

# tile type flags weight name: set the record of a type in tiledata.mul.
tile() {
	local items=$((512 * (4 + 32 * 26))) size=$((4 + 32 * 37))
	local group=$(($1 / 32)) at

	at=$((items + group * size + 4 + $1 % 32 * 37))
	truncate -s $((items + 512 * size)) "$tmp/tiledata.mul"
	{
		le32 "$2" "$3" 0 0
		printf '\0%s' "$4"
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

# lines: put each object of a world on a line.
lines() {
	awk '
		/^(total|block|end|cloc=)/ || !NF { next }
		/^@=/ { if (n++) print s; s = $0; next }
		{ s = s " " $0 }
		END { if (n) print s }'
}
