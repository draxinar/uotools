#!/bin/bash
#
# treefill-test.sh: test treefill.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/files.sh
. ../scripts/files.sh
../scripts/testdata.sh rundir || exit 1

usage='usage: treefill staidx0.mul statics0.mul tiledata.mul itemres.mul'
fails 2 "$usage" ./treefill
fails 2 "$usage" ./treefill a b c
fails 2 "$usage" ./treefill a b c d e
fails 2 "./treefill: invalid option -- 'x'"$'\n'"$usage" ./treefill -x a b c d

# A tree has the resources and the hue of its picture. Leaves that are light get
# a weight of their own. The types beside those of the trees are other things.
tile 0x0D94 0 255 'apple tree'
tile 0x0D9D 0 0 leaves
itemres 0x0D94 '20 3 50 5' '18 3 10 2'
statics <<'END'
0x0D94 0 1 5
0x0D93 11 20 0
0x0DAC 12 20 0
0x0C94 13 20 0
0x0C97 14 20 0
0x0CA9 15 20 0
0x0D9D 6143 4095 -3 1153
END
data=("$tmp"/{staidx0,statics0,tiledata,itemres}.mul)
prints 'total 393216
block 0
@=D
id=1073741825
type=3476
cloc=0 1 5
loc=0 1 5
r=20 3 50 5 50
r=18 3 10 2 10
decayCount=255
end

block 393215
@=D
id=1073741826
type=3485
cloc=6143 4095 -3
loc=6143 4095 -3
hue=1153
decayCount=255
wom_var=int overloadedWeight 254
end

end' ./treefill "${data[@]}"

for ((i = 0; i < 4; i++)); do
	files=("${data[@]}")
	files[i]=$tmp/none
	fails 1 "treefill: cannot open $tmp/none: No such file or directory" \
		./treefill "${files[@]}"
done
fails 1 'treefill: cannot write standard output: No space left on device' \
	full ./treefill "${data[@]}"

for at in 2 3; do
	statics <<<'0x0D94 10 20 5'
	printf '\10' |
		dd of="${data[1]}" bs=1 seek=$at conv=notrunc status=none
	fails 1 "treefill: ${data[1]}: an item of block 514 is outside of it" \
		./treefill "${data[@]}"
done

# A block has no items if its offset is -1, or its size is 0 or negative.
statics </dev/null
{ le32 -1 7 0 9999 0 0 0 -7 0 && tail -c +37 "${data[0]}"; } >"$tmp/idx"
prints $'total 393216\nend' ./treefill "$tmp/idx" "${data[@]:1}"

# The real map has 159 fruit trees. Of these, 115 have fruit, which is resource
# 20, and the others are leaves and trees without any.
rundir=../testdata/rundir
./treefill "$rundir/uogolddemo/"{staidx0,statics0}.mul \
	"$rundir/"{tiledata,itemres}.mul | lines >"$tmp/all.txt"
is map "$(wc -l <"$tmp/all.txt") $(grep -c ' r=20 3 ' "$tmp/all.txt")" '159 115'

finish treefill
