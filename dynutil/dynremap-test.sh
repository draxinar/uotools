#!/bin/bash
#
# dynremap-test.sh: test dynremap.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/check.sh
. ../scripts/check.sh
../scripts/testdata.sh demo || exit 1

usage='usage: dynremap [in.txt]'
fails 2 "$usage" ./dynremap a b
fails 2 "./dynremap: invalid option -- 'x'"$'\n'"$usage" ./dynremap -x

# The first block, the one to its south, and the last. The demo starts at
# column 416 and row 288 of the whole map, whose columns have 512 blocks.
cat >"$tmp/in.txt" <<'END'
total 6144
next 1073741828
block 0
@=D
id=1
loc=3328 2304 0
@=B
id=2
wom_var=str bookPage00 one
	block 2
loc=3335 2311 0
end

block 1
end

block 6143
@=D
id=3
loc=3839 3071 0
end

end
END
sed 's/^total .*/total 393216/; s/^block 0/block 213280/
	s/^block 1$/block 213281/; s/^block 6143/block 245631/' \
	"$tmp/in.txt" >"$tmp/want.txt"
prints "$(cat "$tmp/want.txt")" ./dynremap "$tmp/in.txt"
./dynremap <"$tmp/in.txt" >"$tmp/out.txt"
same 'standard input' "$tmp/out.txt" "$tmp/want.txt"

fails 1 "dynremap: cannot open $tmp/none: No such file or directory" \
	./dynremap "$tmp/none"
fails 1 "dynremap: $tmp/want.txt: 393216 blocks, but the demo has 6144" \
	./dynremap "$tmp/want.txt"
fails 1 'dynremap: cannot write standard output: No space left on device' \
	full ./dynremap "$tmp/in.txt"

# The objects of the demo get the blocks that their places are in.
demo=../testdata/demo/rundir/uogolddemo
make -s -C ../dynconv || exit 1
../dynconv/dynconv -d "$demo/dynidx0.mul" "$demo/dynamic0.mul" "$tmp/demo.txt"
is 'objects away from their blocks' "$(./dynremap "$tmp/demo.txt" | awk '
	/^@=|^end$/ {
		if (loc != "" && !inside) {
			n++
			if (at != block)
				print block, loc
		}
		loc = ""
		inside = 0
	}
	/^block / { block = $2 }
	/^cont=/ { inside = 1 }
	/^loc=/ {
		loc = $0
		split(substr(loc, 5), xyz, " ")
		at = int(xyz[1] / 8) * 512 + int(xyz[2] / 8)
	}
	END { print n, "objects" }' | tail)" '7014 objects'

finish dynremap
