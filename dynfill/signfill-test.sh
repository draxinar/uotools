#!/bin/bash
#
# signfill-test.sh: test signfill.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/files.sh
. ../scripts/files.sh
../scripts/testdata.sh cliloc rundir runuo || exit 1

usage='usage: signfill cliloc.enu signs.cfg ...'
fails 2 "$usage" ./signfill
fails 2 "$usage" ./signfill a
fails 2 "./signfill: invalid option -- 'x'"$'\n'"$usage" ./signfill -x a b

cliloc '1016045 The King'\''s Men  Theater' '7 a\b'

# Maps 0 and 1 are Britannia, and the others have places of their own. The text
# of a sign is a message with its number, or stands there. A sign of another
# type may share its place.
printf '%s\r\n' '# a list' '0 2999 1448 1601 20 #1016045' '' \
	' 1  0xBC4 9 1 -128  Bank of Cove ' '0 2999 1448 1601 20 #7' \
	'0 16383 1448 1601 20 #7' '2 3000 1 1 0 #7' '5 3000 7000 5000 0 #8' \
	>"$tmp/signs.cfg"
prints 'total 393216
block 512
@=D
id=1073741826
type=3012
cloc=9 1 -128
loc=9 1 -128
wom_var=str lookAtText Bank\ of\ Cove
decayCount=255
end

block 92872
@=D
id=1073741825
type=2999
cloc=1448 1601 20
loc=1448 1601 20
wom_var=str lookAtText The\ King'\''s\ Men\ \ Theater
decayCount=255
@=D
id=1073741827
type=16383
cloc=1448 1601 20
loc=1448 1601 20
wom_var=str lookAtText a\\b
decayCount=255
end

end' ./signfill "$tmp/cliloc.enu" "$tmp/signs.cfg"

# The first line for a type at a place counts, in the order of the files. With -
# for a text, there is no such sign. A post has no text.
printf '%s\n' '0 2999 1 1 0 a' '0 2999 2 1 0 -' '0 2999 3 1 0 b' \
	'0 2999 3 1 0 -' '0 2999 4 1 0 - c' >"$tmp/first.cfg"
printf '%s\n' '0 2999 1 1 0 x' '0 2999 1 1 5 d' '0 2999 2 1 0 x' \
	'0 3000 2 1 0 e' '0 2999 4 1 0 x' '0 2999 5 1 0 -' '0 2975 4 1 0 ' \
	'0 2975 4 1 0 x' >"$tmp/second.cfg"
is 'two lists' "$(./signfill "$tmp/cliloc.enu" "$tmp/"{first,second}.cfg |
	lines | sed 's/.* type=\(.*\) decay.*/\1/')" "\
2999 loc=1 1 0 wom_var=str lookAtText a
2999 loc=3 1 0 wom_var=str lookAtText b
2999 loc=4 1 0 wom_var=str lookAtText -\ c
2999 loc=1 1 5 wom_var=str lookAtText d
3000 loc=2 1 0 wom_var=str lookAtText e
2975 loc=4 1 0"

# wrong want line ...: check that signfill stops at each of the lines.
wrong() {
	local line want=$1

	shift
	for line; do
		printf '%s\n' '0 2999 1 1 0 #7' "$line" >"$tmp/a.cfg"
		fails 1 "signfill: $tmp/a.cfg:2: want $want" \
			./signfill "$tmp/cliloc.enu" "$tmp/a.cfg"
	done
}
wrong 'a map and the type of a sign' x 0 '0 x 1 1 0 #7' 'x 2999 1 1 0 #7' \
	'-1 2999 2 1 0 #7' '0 0 2 1 0 #7' '0 -5 2 1 0 #7' '0 16384 2 1 0 #7'
wrong 'a place on the map' '0 2999 2 1' '1 2999 6144 1 0 #7' '0 2999 2 1 x #7'
wrong 'the number of a message after #' '0 2999 2 1 0 #' '0 2999 2 1 0 #x' \
	'0 2999 2 1 0 #8' '0 2999 2 1 0 #7 a'

for i in 0 1 2; do
	files=("$tmp/cliloc.enu" "$tmp/"{signs,first}.cfg)
	files[i]=$tmp/none
	fails 1 "signfill: cannot open $tmp/none: No such file or directory" \
		./signfill "${files[@]}"
done
fails 1 'signfill: cannot write standard output: No space left on device' \
	full ./signfill "$tmp/cliloc.enu" "$tmp/signs.cfg"

# RunUO's own signs and those of data, with the messages of client 3.0.8z.
make -s -C ../uopatch uortp || exit 1
../uopatch/uortp -x -i -d "$tmp" ../testdata/cliloc/3-0-8z.rtp 2>/dev/null
./signfill "$tmp/cliloc.enu" data/signs.cfg \
	../testdata/runuo/Data/signs.cfg | lines >"$tmp/all.txt"
is RunUO "$(wc -l <"$tmp/all.txt")
$(sed -n 's/^@=D id=[0-9]* //; / loc=1355 1835 16 /p' "$tmp/all.txt")" '458
type=4759 loc=1355 1835 16 wom_var=str lookAtText To\ Britain decayCount=255
type=4765 loc=1355 1835 16 wom_var=str lookAtText To\ Trinsic decayCount=255'

# Every sign and post is of a type that stays in place by its weight of 255.
is weights "$(sed 's/.* type=\([0-9]*\) .*/\1/' "$tmp/all.txt" | sort -u |
	while read -r type; do
		od -An -tu1 -N1 -j $((428040 + 37 * type + 4 * (type / 32))) \
			../testdata/rundir/tiledata.mul
	done | sort -u)" ' 255'

finish signfill
