#!/bin/bash
#
# test.sh: test mapimg.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/files.sh
. ../scripts/files.sh
../scripts/testdata.sh rundir world || exit 1
make -s -C ../dynconv || exit 1

# picture arg ...: print the picture that mapimg draws from the files in $tmp,
# with a line for each row and a letter for each pixel.
picture() {
	./mapimg "$@" "$tmp" >"$tmp/picture" || return
	tail -n +4 "$tmp/picture" | od -An -v -t x1 -w3 |
		awk -v width="$(sed -n '2s/ .*//p' "$tmp/picture")" '
			BEGIN {
				letter["000000"] = "."
				letter["0000ff"] = "b"
				letter["00ff00"] = "g"
				letter["00ffff"] = "c"
				letter["ff0000"] = "r"
				letter["ff00ff"] = "m"
				letter["ffff00"] = "y"
				letter["ffffff"] = "w"
				letter["ffa500"] = "o"
				letter["ff8000"] = "O"
				letter["0080ff"] = "B"
				letter["c000ff"] = "P"
				letter["ff8080"] = "k"
				letter["80ff00"] = "l"
				letter["800000"] = "R"
				letter["807f00"] = "G"
			}
			{
				c = $1 $2 $3
				printf "%s%s", c in letter ? letter[c] : c,
					NR % width ? "" : "\n"
			}'
}

# color type value: set the color of a type in radarcol.mul, where those of
# items start at 0x4000.
color() {
	truncate -s 131072 "$tmp/radarcol.mul"
	le32 "$2" | head -c 2 | dd of="$tmp/radarcol.mul" bs=2 seek=$(($1)) \
		conv=notrunc status=none
}
blue=0x001F green=0x03E0 cyan=0x03FF red=0x7C00 magenta=0x7C1F yellow=0x7FE0
white=0x7FFF

usage='usage: mapimg [-nrst] [-a x,y,WxH] [-g scale] [-k kinds] '
usage+='[-m resource] [-z max] dir ...'
fails 2 "$usage" ./mapimg
for args in '-a 1,2,3' '-a 1,2,0x1' '-a 1,2,1x0' '-g 0' '-g 65' '-g 2x' \
	'-k Q' '-k Nn' '-m 0' '-m 65536' '-z -129' '-z 128'; do
	# shellcheck disable=SC2086
	fails 2 "$usage" ./mapimg $args "$tmp"
done
fails 2 "$usage" ./mapimg -k '' "$tmp"
fails 2 "./mapimg: invalid option -- 'x'"$'\n'"$usage" ./mapimg -x "$tmp"

# The map of a later client is wider.
color 1 $green
for width in 6144 7168; do
	columns=$((width / 8))
	ground $((width - 1)) 4095 0 1
	is "map $width" "$(picture -a $((width - 2)),4094,2x2)" $'..\n.g'
	fails 1 "mapimg: the area is not on the map, which is $(
		)0,0,${width}x4096" ./mapimg -a $width,4095,1x1 "$tmp"
	rm "$tmp/map0.mul"
done

# The small map of the demo.
mapx=3328
mapy=2304
columns=64
rows=96
ground 3328 2304 0 1
ground 3329 2304 9 2
ground 3328 2305 -9 3
ground 3839 3071 0 2
color 2 $blue
color 3 $yellow
is ground "$(picture -a 3328,2304,3x2)" $'gb.\ny..'
is 'last tile' "$(picture -a 3838,3070,2x2)" $'..\n.b'
is scale "$(picture -a 3328,2304,2x2 -g 3)" "gggbbb
gggbbb
gggbbb
yyy...
yyy...
yyy..."
is 'scale 64' "$(picture -a 3328,2304,1x1 -g 64 | sort | uniq -c)" \
	"     64 $(printf 'g%.0s' {1..64})"
./mapimg "$tmp" >"$tmp/picture"
is 'whole map' "$(head -n 3 "$tmp/picture") $(stat -c %s "$tmp/picture")" \
	"P6
512 768
255 $((15 + 512 * 768 * 3))"

# The highest item counts, and of two at the same height the first one. Type 0
# is no item, and one without a color does not show.
color 0x4000 $white
color 0x4010 $red
color 0x4011 $magenta
statics <<'END'
0x10 3328 2304 5
0x11 3328 2304 4
0x10 3329 2304 5
0x11 3329 2304 5
0x00 3330 2304 0
0x12 3328 2305 9
0x10 3330 2305 20
0x11 3330 2305 -20
0x10 3331 2304 127
0x11 3331 2305 -128
END
is items "$(picture -s -a 3328,2304,3x2)" $'rr.\ny.r'
is 'lowest and highest' "$(picture -s -a 3331,2304,1x2)" $'r\nm'
is 'items to 127' "$(picture -z 127 -a 3331,2304,1x2)" $'r\nm'
is 'items to 126' "$(picture -z 126 -a 3331,2304,1x2)" $'.\nm'
is 'items to -128' "$(picture -z -128 -a 3331,2304,1x2)" $'.\nm'
is 'items to 19' "$(picture -z 19 -a 3328,2304,3x2)" $'rr.\ny.m'
is 'items to 4' "$(picture -z 4 -a 3328,2304,3x2)" $'mb.\ny.m'
is 'items to -21' "$(picture -z -21 -a 3328,2304,3x2)" $'gb.\ny..'

# texture type number: give a type of ground a texture in tiledata.mul.
texture() {
	local group=$(($1 / 32))

	le32 "$2" | dd of="$tmp/tiledata.mul" bs=1 conv=notrunc status=none \
		seek=$((group * 836 + 4 + $1 % 32 * 26 + 4))
}

# quarters size color color color color: write a texture with size pixels in a
# row and a color in each quarter.
quarters() {
	awk -v n="$1" 'BEGIN {
		for (y = 0; y < n; y++)
			for (x = 0; x < n; x++)
				print ARGV[1 + (y >= n / 2) * 2 + (x >= n / 2)]
	}' "${@:2}" | xargs printf '%b'
}

# index number ...: write texidx.mul, with three numbers for each texture.
index() {
	le32 "$@" >"$tmp/texidx.mul"
	truncate -s 49152 "$tmp/texidx.mul"
}

# Types 3 and 4 have textures that are missing, and type 5 one that the index
# lacks. Type 2 stays black.
tile 0 0 0 nothing
texture 1 1
texture 2 1
texture 6 2
texture 3 3
texture 4 257
texture 5 4096
ground 3329 2304 9 6
ground 3329 2305 0 4
ground 3328 2306 0 5
ground 3329 2306 0 2
color 4 $cyan
color 5 $magenta
{
	quarters 64 '\\37\\0' '\\340\\3' '\\0\\174' '\\377\\177'
	quarters 128 '\\377\\177' '\\0\\174' '\\340\\3' '\\37\\0'
} >"$tmp/texmaps.mul"
index -1 -1 -1 0 8192 0 8192 32768 0 -1 0 0 -1 0 0
is textures "$(picture -t -a 3328,2304,2x3 -g 2)" \
	$'bgwr\nrwgb\nyycc\nyycc\nmm..\nmm..'
is 'one texture' "$(picture -t -a 3328,2304,1x1 -g 4)" $'bbgg\nbbgg\nrrww\nrrww'
is 'textures and items' "$(picture -t -z 4 -a 3328,2304,2x1 -g 2)" \
	$'mmwr\nmmgb'
for at in 8193 40961; do
	index 0 0 0 0 8192 0 $at 32768 0
	fails 1 "mapimg: $tmp/texidx.mul: texture 2 is past the end of $(
		)$tmp/texmaps.mul" ./mapimg -t "$tmp"
done
ground 3329 2304 9 2

# A block that has any ground with the resource is red. Types from 0x25A to
# 0x261 are rock, though the ones around them are caves.
ground 3345 2305 0 0x00E4
ground 3352 2304 0 0x025A
ground 3360 2304 0 0x0245
color 0x00E4 $green
itemres 0x1968 '45 3 1 1 1' '44 3 1 1 1'
is rock "$(picture -m 44 -a 3343,2304,18x2)" \
	$'.RRRRRRRRRRRRRRRR.\n.RGRRRRRRRRRRRRRR.'
itemres 0x1964 '44 3 1 1 1'
is cave "$(picture -m 44 -a 3359,2311,10x2)" $'.RRRRRRRR.\n..........'
is 'no resource' "$(picture -m 45 -a 3359,2311,10x2)" $'..........\n..........'
for resource in 1 65535; do
	itemres 0x1964 "$resource 3 1 1 1"
	is "resource $resource" "$(picture -m $resource -a 3359,2311,3x2)" \
		$'.RR\n...'
done

# A type of ground that the server lacks, and more colors than there are types.
ground 3345 2305 0 0xC0E4
itemres 0x1968 '44 3 1 1 1'
truncate -s 200000 "$tmp/radarcol.mul"
index 0
is 'high type' "$(picture -t -m 44 -a 3344,2304,3x2)" $'...\n...'

# Each type of ground yields what an item of one type has. A map with a type in
# each block, up to 0x7FF and then from 0x3D00 on, tells which.
mkdir "$tmp/types"
LC_ALL=C awk 'BEGIN {
	for (i = 0; i < 2560; i++) {
		type = i < 2048 ? i : i - 2048 + 15616
		printf "%c%c%c%c", 0, 0, 0, 0
		for (j = 0; j < 64; j++)
			printf "%c%c%c", type % 256, int(type / 256), 0
	}
}' >"$tmp/types/map0.mul"
truncate -s $((6144 * 196)) "$tmp/types/map0.mul"
truncate -s 131072 "$tmp/types/radarcol.mul"

# yields item: the types of ground that yield what an item has.
yields() {
	itemres "$1" '44 3 1 1 1'
	./mapimg -m 44 -a 3328,2304,216x768 "$tmp/types" "$tmp" |
		tail -n +4 | od -An -v -t x1 -w8 | awk '{
			row = int((NR - 1) / 81)
			block = (NR - 1) % 81 / 3
			if (row % 8 == 0 && block == int(block) && $1 == "80")
				print block * 96 + row / 8
		}' | sort -n | awk '
			{ type = $1 < 2048 ? $1 : $1 - 2048 + 15616 }
			NR == 1 || type != last + 1 {
				if (NR > 1)
					printf "-%X", last
				printf " %X", type
			}
			{ last = type }
			END { printf "-%X\n", last }'
}
is yields "$(for item in 0x19{64,65,66,67,68,69,6A,6B,6C,77,78,79}; do
	echo "$item$(yields "$item")"
done)" '0x1964 245-259 262-265
0x1965 C4-C7
0x1966 3-6
0x1967 AC-AF
0x1968 E4-E7 F4-F7 104-107 122-125 1D3-1DA 21F-230 235-238 25A-261 266-26D '\
'2BC-2CB 6DA-6DD 6EB-6FE 70D-714 71D-720 72B-732 73B-73E 749-750 759-75C '\
'7C1-7C8 7D1-7D4
0x1969 16-19
0x196A 11A-11D
0x196B 3DC0-3DF1
0x196C A8-AB 136-137
0x1977 71-78
0x1978 9-15 150-15C
0x1979 1F4-1F7'

# Marks. What is in a container does not show, and the last object counts.
cat >"$tmp/world.txt" <<'END'
total 6144
block 0
@=D
loc=3328 2304 0
@=C
loc=3329 2304 0
@=N
loc=3329 2304 0
@=D
cont=1073741825
loc=3330 2304 0
@=D
cont=0
loc=3330 2305 0
end
end

END
../dynconv/dynconv -e "$tmp/world.txt" "$tmp/dynidx0.mul" "$tmp/dynamic0.mul"
is 'items of a save' "$(picture -k D -a 3328,2304,3x2)" $'yb.\nycy'
is 'containers' "$(picture -k C -a 3328,2304,3x2 -g 2)" "ggoo..
ggoo..
yycc..
yycc.."
is 'all kinds' "$(picture -k BCDEGMNPSWXZ -a 3328,2304,3x2)" $'yc.\nycy'

# Each kind has its color, on a red block too.
{
	printf 'total 6144\nblock 193\n'
	x=3344 y=2312
	for kind in B C D E G M N P S W X Z; do
		printf '@=%s\nloc=%d %d 0\n' $kind $x $y
		x=$((x + 1))
		[ $x -lt 3348 ] || { x=3344 y=$((y + 1)); }
	done
	printf 'end\n\nend\n'
} >"$tmp/world.txt"
ground 3344 2319 0 0x00E4
itemres 0x1968 '44 3 1 1 1'
../dynconv/dynconv -e "$tmp/world.txt" "$tmp/dynidx0.mul" "$tmp/dynamic0.mul"
is 'colors of kinds' "$(picture -k BCDEGMNPSWXZ -m 44 -a 3344,2312,5x4)" \
	$'moygR\nwOcrR\nBPklR\nRRRRR'

# The far edges of a region belong to it. The server leaves out those whose size
# is negative.
cat >"$tmp/regions.txt" <<'END'
version 64207
1 3401 2401 3 2 -5 20 0 AB 0 0 0 0 0
2 3390 2390 9 30 -5 20 0 B 0 0 0 0 0
3 3400 2402 -1 0 -5 20 0 C 0 0 0 0 0
4 3403 2404 0 -3 -5 20 0 D 0 0 0 0 0
5 3401 2404 3 0 20 -5 0 E 0 0 0 0 0
END
is regions "$(picture -r -a 3398,2400,8x5)" ".r......
.r.rrrr.
.r.r..r.
.r.rrrr.
.r......"
is 'regions at scale 3' "$(picture -r -a 3401,2403,4x2 -g 3)" "r..........r
r..........r
rrrrrrrrrrrr
............
............
............"

# The font is the last of ten, and here it has only an A of 2 x 3 pixels below a
# row without ink, a B and a \351 of one below such a row, and a \377 with ink at
# the far end of its first row.
{
	head -c $((9 * (1 + 224 * 3) + 1 + 33 * 3)) /dev/zero
	printf '\2\4\4\0\0\0\0\1\0\0\1\1\0\0\0\0\0\1\0\1\2\4\0\0\0\1'
	head -c $((166 * 3)) /dev/zero
	printf '\1\2\4\0\0\0\1'
	head -c $((21 * 3)) /dev/zero
	printf '\3\1\4\0\0\0\0\0\1'
} >"$tmp/fonts.mul"
color 0 $blue

# regions 'x y width height name' ...: write a regions.txt.
regions() {
	local name x y width height

	for r; do
		read -r x y width height name <<<"$r"
		echo "1 $x $y $width $height -5 20 0 $name 0 0 0"
	done >"$tmp/regions.txt"
}

# The name of a region has a black rim, and starts at the top left corner. The
# others here are out of sight.
regions '3401 2401 7 6 AB' '3410 2401 7 6 A' '3401 2409 7 6 A'
is names "$(picture -n -a 3400,2400,10x9)" "bbbbbbbbbb
brrrrrrrrb
br.....brb
br.www.brb
br.w...brb
br..w.bbrb
brb...bbrb
brrrrrrrrb
bbbbbbbbbb"
is 'names at scale 8' "$(picture -n -a 3401,2401,1x1 -g 8)" "rrrrrrrr
r.....bb
r.www.bb
r.w...bb
r..w.bbb
rb...bbb
rbbbbbbb
rbbbbbbb"

# A letter without a picture takes no place, and a name without ink none.
regions $'3401 2401 7 6 \1A\351\37B' '3401 2401 7 6 CC'
is 'letters of a name' "$(picture -n -a 3401,2401,8x7)" "rrrrrrrr
r......r
r.wwww.r
r.w....r
r..w.bbr
rb...bbr
rrrrrrrr"

# A letter can fill its first row.
regions $'3401 2401 7 6 A\377'
is 'a tall letter' "$(picture -n -a 3401,2401,1x1 -g 9)" "rrrrrrrrr
rbbbb...b
r.....w.b
r.ww....b
r.w..bbbb
r..w.bbbb
rb...bbbb
rbbbbbbbb
rbbbbbbbb"

# Names keep clear of each other. The one of the largest region is first, and
# others go into the next free row, or up to the right edge.
regions '3400 2400 17 11 B' '3400 2400 17 12 A' '3400 2400 17 10 B'
is 'names in a region' "$(picture -n -a 3400,2400,18x13)" "rrrrrrrrrrrrrrrrrr
r....bbbbbbbbb...r
r.ww.bbbbbbbbb.w.r
r.w..bbbbbbbbb...r
r..w.bbbbbbbbbbbbr
rb...bbbbbbbbbbbbr
rbbbbbbbbbbbbbbbbr
r...bbbbbbbbbbbbbr
r.w.bbbbbbbbbbbbbr
r...bbbbbbbbbbbbbr
rrrrrrrrrrrrrrrrrr
rrrrrrrrrrrrrrrrrr
rrrrrrrrrrrrrrrrrr"

# This one would be too near.
regions '3400 2400 13 6 A' '3400 2400 13 6 B'
is 'space between names' "$(picture -n -a 3400,2400,14x7)" "rrrrrrrrrrrrrr
r....bbbbbbbbr
r.ww.bbbbbbbbr
r.w..bbbbbbbbr
r..w.bbbbbbbbr
rb...bbbbbbbbr
rrrrrrrrrrrrrr"

# The name of a small region is to the right of it, below or above.
regions '3402 2404 1 1 B'
is 'name to the right' "$(picture -n -a 3400,2402,8x5)" "bbbbbbbb
bbbb...b
bbrr.w.b
bbrr...b
bbbbbbbb"
is 'name below' "$(picture -n -a 3400,2403,6x7)" "bbbbbb
bbrrbb
bbrrbb
bb...b
bb.w.b
bb...b
bbbbbb"
is 'name above' "$(picture -n -a 3400,2400,6x7)" "bbbbbb
bb...b
bb.w.b
bb...b
bbrrbb
bbrrbb
bbbbbb"
is 'no place for a name' "$(picture -n -a 3400,2403,6x4)" "bbbbbb
bbrrbb
bbrrbb
bbbbbb"

# The name of a region that starts outside of the picture is in it.
regions '3390 2390 30 30 B'
is 'part of a region' "$(picture -n -a 3400,2400,6x5)" "bbbbbb
b...bb
b.w.bb
b...bb
bbbbbb"

# The first directory that has a file counts, and names can be in any case. The
# colors of a client take 65536 bytes.
mkdir "$tmp/empty" "$tmp/other"
head -c 65536 "$tmp/radarcol.mul" >"$tmp/other/RadarCol.MUL"
color 1 $white

# corner dir ...: the color of the first place of the map.
corner() {
	./mapimg -a 3328,2304,1x1 "$@" | tail -c 3 | od -An -t x1
}
is 'second directory' "$(corner "$tmp/empty" "$tmp/other" "$tmp")" ' 00 ff 00'
is 'first directory' "$(corner "$tmp" "$tmp/other")" ' ff ff ff'

# Of names that differ in case, the one in small letters counts.
cp "$tmp/radarcol.mul" "$tmp/other/RADARCOL.MUL"
is 'mixed case' "$(corner "$tmp/other" "$tmp")" ' 00 ff 00'
cp "$tmp/radarcol.mul" "$tmp/other/"
rm "$tmp/other/RADARCOL.MUL"
is 'small letters' "$(corner "$tmp/other" "$tmp")" ' ff ff ff'

# Every file that is missing or cut off.
one='-a 3328,2304,1x1'
missing() {
	mv "$tmp/$1" "$tmp/empty/"
	# shellcheck disable=SC2086
	fails 1 "mapimg: there is no $1" ./mapimg $one "${@:2}" "$tmp"
	mv "$tmp/empty/$1" "$tmp/"
}
missing map0.mul
missing radarcol.mul
missing staidx0.mul -s
missing statics0.mul -s
missing tiledata.mul -t
missing texidx.mul -t
missing texmaps.mul -t
missing itemres.mul -m 44
missing dynidx0.mul -k N
missing dynamic0.mul -k N
missing regions.txt -r
missing fonts.mul -n
cut() {
	head -c "$2" "$tmp/$1" >"$tmp/empty/$1"
	# shellcheck disable=SC2086
	fails 1 "mapimg: $tmp/empty/$1: $3" ./mapimg $one "${@:4}" \
		"$tmp/empty" "$tmp"
	rm "$tmp/empty/$1"
}
cut map0.mul 1204223 'no map has 6143 blocks'
cut radarcol.mul 65535 'the file is cut off'
cut staidx0.mul 73716 '6143 blocks, want 6144' -s
cut texidx.mul 0 'the file is cut off' -t
cut texidx.mul 49151 'the file is cut off' -t
cut dynidx0.mul 36864 'no map has 3072 blocks' -k N
for size in 0 6056 6171 6745 $(($(stat -c %s "$tmp/fonts.mul") - 1)); do
	cut fonts.mul $size 'the file is cut off' -n
done
fails 1 "mapimg: cannot read $tmp/none: No such file or directory" \
	./mapimg "$tmp/none" "$tmp"
fails 1 "mapimg: cannot read $tmp/map0.mul: Not a directory" \
	./mapimg "$tmp/map0.mul"

for area in 3327,2304,1x1 3328,2303,1x1 3840,2304,1x1 3328,3072,1x1 \
	3839,2304,2x1 3328,3071,1x2 3328,2304,2147483647x1; do
	fails 1 "mapimg: the area is not on the map, which is $(
		)3328,2304,512x768" ./mapimg -a $area "$tmp"
done
fails 1 'mapimg: cannot write standard output: No space left on device' \
	full ./mapimg "$tmp"

# Each place in Britain with an object has a mark on a map that is black but for
# its rock.
rundir=../testdata/rundir
world=../testdata/world/uogolddemo
mkdir "$tmp/black"
truncate -s 131072 "$tmp/black/radarcol.mul"
want=$(../dynconv/dynconv -d "$world/dynidx0.mul" "$world/dynamic0.mul" | awk '
	BEGIN { x = -1 }
	/^(@=|end$)/ {
		if (!cont && x >= 0 && x < 300 && y >= 0 && y < 300)
			n += !seen[x, y]++
		x = -1
		cont = 0
	}
	/^cont=[^0]/ { cont = 1 }
	/^loc=/ { x = substr($1, 5) - 1400; y = $2 - 1500 }
	END { print n }')
is 'the objects of Britain' "$(./mapimg -a 1400,1500,300x300 -m 44 -s \
	-k BCDEGMNPSWXZ "$tmp/black" $world "$rundir/uogolddemo" "$rundir" |
	tail -n +4 | od -An -v -t x1 -w3 | grep -vc '[08]0 00 00')" "$want"

finish mapimg
