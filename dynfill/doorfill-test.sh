#!/bin/bash
#
# doorfill-test.sh: test doorfill.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/files.sh
. ../scripts/files.sh
../scripts/testdata.sh demo doors rundir runuo || exit 1
make -s -C ../dynconv || exit 1

usage='usage: doorfill map0.mul staidx0.mul statics0.mul tiledata.mul'
usage+=' doors.jsdata DoorGenerator.cs [world.txt]'
fails 2 "$usage" ./doorfill
fails 2 "$usage" ./doorfill a b c d e
fails 2 "$usage" ./doorfill a b c d e f g h
fails 2 "./doorfill: invalid option -- 'x'"$'\n'"$usage" \
	./doorfill -x a b c d e f

rules=../testdata/runuo/Scripts/Misc/DoorGenerator.cs
data=("$tmp/map0.mul" "$tmp/staidx0.mul" "$tmp/statics0.mul" \
	"$tmp/tiledata.mul" "$tmp/doors.jsdata" "$rules")
echo 3 >"$tmp/doors.jsdata"
empty=$'total 393216\nend'

# doors: the type and the place of each door in a world on standard input.
doors() {
	awk -F = '
		/^@=/ { type = "" }
		$1 == "type" { type = $2 }
		$1 == "loc" && type >= 1701 && type <= 1716 { print type, $2 }'
}

# hung: the doors that doorfill hangs in the world without objects.
hung() {
	./doorfill "${data[@]}" <<<"$empty" | doors
}

# hungby kind type x y z [property]: the doors that it hangs in a world with one
# object.
hungby() {
	printf '%s\n' 'total 393216' "block $(blockat "$3" "$4")" "@=$1" id=1 \
		"type=$(($2))" "loc=$3 $4 $5" ${6:+"$6"} end end |
		./doorfill "${data[@]}" | doors
}

# Doors, with hinges on the west, east, south and north.
W=1701 E=1703 S=1709 N=1711

door=0x20000000
impassable=0x40
surface=0x200
bridge=0x600
for type in $W $E $S $N; do
	tile "$type" $door 255 'wooden door' 20
done
tile $N $door 90 'light door' 20
floor=0x0100 stairs=0x0101 table=0x0102 rock=0x0103 hay=0x0104 open=0x0105
tile $floor $surface 255 floor
tile $stairs $bridge 255 stairs 11
tile $table $((surface | impassable)) 255 table 6
tile $rock $impassable 255 rock 5
tile $hay 0 5 hay 5
tile $open $door 255 'open door' 20
ground 0 0 0

# A post, a wall to the east and one to the south, and the ends of walls beside
# openings.
post=0x1A ewall=0x1C swall=0x1B
eastend=0x1E southend=0x1F northend=0x20 westend=0x21

# An opening is one or two tiles wide, and goes to the east or to the south.
statics <<END
$westend 300 800 0
$eastend 302 800 0
$westend 310 800 0
$eastend 313 800 0
$northend 320 800 0
$southend 320 802 0
$northend 330 800 0
$southend 330 803 0
END
prints "total 393216
block 19044
@=D
id=1073741825
type=$W
cloc=301 800 0
loc=301 800 0
decayCount=255
end

block 19556
@=D
id=1073741826
type=$W
cloc=311 800 0
loc=311 800 0
decayCount=255
end

block 20068
@=D
id=1073741827
type=$E
cloc=312 800 0
loc=312 800 0
decayCount=255
end

block 20580
@=D
id=1073741828
type=$S
cloc=320 801 0
loc=320 801 0
decayCount=255
end

block 21092
@=D
id=1073741829
type=$N
cloc=330 801 0
loc=330 801 0
decayCount=255
wom_var=int overloadedWeight 254
@=D
id=1073741830
type=$S
cloc=330 802 0
loc=330 802 0
decayCount=255
end

end" ./doorfill "${data[@]}" <<<"$empty"

# Both frames are at one height and of types that fit their sides.
statics <<END
$westend 300 800 0
$westend 302 800 0
$eastend 310 800 0
$eastend 312 800 0
$westend 320 800 0
$eastend 322 800 1
$westend 330 800 0
$eastend 331 800 0
$westend 340 800 0
$eastend 344 800 0
$northend 350 800 0
$northend 350 802 0
$southend 360 800 0
$southend 360 803 0
$northend 370 800 0
$southend 370 801 0
$northend 380 800 0
$southend 380 804 0
$floor 390 800 0
$floor 392 800 0
0x3FFF 400 800 0
0x3FFF 402 800 0
$swall 410 800 0
$swall 412 800 0
$ewall 420 800 0
$ewall 420 802 0
END
is frames "$(hung)" ''

# A piece of wall can be the frame of several openings. Two pieces at one place
# are the frame of one door.
statics <<END
$post 300 800 0
$post 302 800 0
$post 304 800 0
$post 300 802 0
$ewall 310 800 0
$ewall 310 800 0
$ewall 312 800 0
$swall 320 800 0
$swall 320 802 0
END
is posts "$(hung)" "$W 301 800 0
$S 300 801 0
$W 303 800 0
$W 311 800 0
$S 320 801 0"

# openings height item ...: the doors at height 0 in openings of one tile, at x
# 301, 311 and so on. The ground is at a height, and each opening has one item
# "type z".
openings() {
	local item x=300 z=$1

	shift
	for item; do
		ground $((x + 1)) 800 "$z"
		echo "$westend $x 800 0"
		echo "$eastend $((x + 2)) 800 0"
		echo "${item% *} $((x + 1)) 800 ${item#* }"
		x=$((x + 10))
	done | statics
	hung
}

# A door stands on the ground, on an item or halfway up the stairs.
is floor "$(openings -20 "$floor 0" "$floor 1" "$floor -1" "$stairs -5" \
	"$stairs -11" "$table -6" "$rock -5" "$hay -5")" "$W 301 800 0
$W 331 800 0"

# It needs 16 of room.
is room "$(openings 0 "$rock -5" "$rock -4" "$rock 0" "$rock 15" "$rock 16" \
	"$table 0" "$floor 1" "$floor 16" "$stairs -5" "$stairs -4" "$hay 0" \
	"$open -20" "$open -19")" "$W 301 800 0
$W 341 800 0
$W 371 800 0
$W 381 800 0
$W 401 800 0
$W 411 800 0"

# Both doors of an opening hang, or none.
ground 332 800 1
ground 340 802 -1
statics <<END
$westend 310 800 0
$rock 311 800 0
$eastend 313 800 0
$westend 320 800 0
$rock 322 800 0
$eastend 323 800 0
$westend 330 800 0
$eastend 333 800 0
$northend 340 800 0
$southend 340 803 0
END
is both "$(hung)" ''

# The items of a world count too, but what is in a container and people do not.
statics <<END
$westend 300 800 0
$eastend 302 800 0
END
ground 301 800 0
hangs="$W 301 800 0"
is there "$(hungby D $W 301 800 0)" ''
is there "$(hungby D $W 301 800 -2)" ''
for kind in B C D W X Z; do
	is "kind $kind" "$(hungby $kind $rock 301 800 0)" ''
done
is hay "$(hungby D $hay 301 800 0)" "$hangs"
is 'height of 16 bits' "$(hungby D $rock 301 800 65536)" ''
is elsewhere "$(hungby D $rock 302 800 0)" "$hangs"
is contained "$(hungby D $rock 301 800 0 cont=2)" "$hangs"
is person "$(hungby N $rock 301 800 0)" "$hangs"
is unknown "$(hungby D 99999 301 800 0)" "$hangs"
is unknown "$(hungby D -1 301 800 0)" "$hangs"
ground 301 800 -20
is ground "$(hung)" ''
is board "$(hungby D $floor 301 800 0)" "$hangs"

# Doors hang in towns, with some openings left out, and nothing is off the map.
statics <<END
$westend 249 800 0
$eastend 251 800 0
$westend 250 810 0
$eastend 252 810 0
$westend 774 800 0
$eastend 776 800 0
$westend 775 810 0
$eastend 777 810 0
$westend 1342 1743 0
$eastend 1345 1743 0
$westend 1342 1744 0
$eastend 1345 1744 0
$westend 6142 3000 0
$northend 5200 4094 0
$northend 5200 4093 0
$southend 5200 4095 0
END
is towns "$(hung)" "$W 251 810 0
$W 775 800 0
$W 1343 1744 0
$E 1344 1744 0
$S 5200 4094 0"

# The doors of a list come first, also elsewhere, each where it fits and is a
# door. The other openings get theirs by the rule.
metal=1653
tile $metal $door 255 'metal door' 20
printf '%s\r\n' 3 "$((metal))|metal door|0|12|301|800|0|0|0|2" \
	"$E|#|0|12|101|100|-20|0" "$E|#|0|12|103|100|-19|0" \
	"$((rock))|#|0|12|105|100|-20|0" "$N|#|0|12|101|100|-20|0" \
	>"$tmp/doors.jsdata"
ground 101 100 -20
ground 103 100 -20
ground 105 100 -20
ground 301 800 0
statics <<END
$westend 300 800 0
$eastend 302 800 0
$westend 310 800 0
$eastend 312 800 0
$rock 300 800 0
$rock 302 800 0
$rock 100 100 -20
$rock 102 100 -20
$rock 104 100 -20
$rock 106 100 -20
END
is list "$(./doorfill "${data[@]}" <<<"$empty" | sed -n '
	s/^type=//p; s/^loc=//p' | xargs)" \
	"$E 101 100 -20 $metal 301 800 0 $W 311 800 0"
is 'a door of the world' "$(./doorfill "${data[@]}" <<<"$(printf '%s\n' \
	'total 393216' "block $(blockat 301 800)" @=D id=1 "type=$E" \
	'loc=301 800 0' end end)" | grep -c '^type=')" 2

# Something is on both sides of a door of the list, next to it or to a second
# door. It is on the map or in the world, and at the height of the door.
printf '%s\n' "$E|#|0|12|401|800|0" "$N|#|0|12|411|801|0" \
	"$W|#|0|12|421|800|0" "$E|#|0|12|422|800|0" "$S|#|0|12|431|802|0" \
	"$N|#|0|12|431|801|0" "$E|#|0|12|441|800|0" "$E|#|0|12|451|800|0" \
	"$W|#|0|12|461|800|0" "$E|#|0|12|463|800|0" "$E|#|0|12|471|800|0" \
	"$E|#|0|12|0|800|0" "$N|#|0|12|480|4095|0" >"$tmp/doors.jsdata"
statics <<END
$rock 400 800 0
$rock 402 800 0
$rock 411 800 0
$rock 411 802 0
$rock 420 800 0
$rock 423 800 0
$rock 431 800 0
$rock 431 803 0
$rock 450 800 0
$rock 460 800 0
$rock 464 800 0
$rock 470 800 0
$rock 472 800 16
$rock 1 800 0
$rock 480 4094 0
END
held="$E 401 800 0
$N 411 801 0
$W 421 800 0
$E 422 800 0
$S 431 802 0
$N 431 801 0"
is held "$(hung)" "$held"
is 'held by the world' "$(hungby D $rock 452 800 0)" "$held
$E 451 800 0"
echo 3 >"$tmp/doors.jsdata"

# The lists of types and towns are those of the source file. Type 0x3001 is on
# all four sides here, Ilshenar is another map, and no town is off the map.
sed 's/$/\r/' >"$tmp/rules.cs" <<'END'
		private static Rectangle2D[] m_BritRegions = new Rectangle2D[]
			{
				new Rectangle2D( new Point2D( 10, 20 ), new Point2D( 40, 50 ) ),
				new Rectangle2D( new Point2D( 100, 20 ), new Point2D( 110, 50 ) ),
				new Rectangle2D( new Point2D( -5, 90 ), new Point2D( 40, 99 ) )
			};

		private static Rectangle2D[] m_IlshRegions = new Rectangle2D[]
			{
				new Rectangle2D( new Point2D( 200, 0 ), new Point2D( 300, 200 ) )
			};

		private static int[] m_SouthFrames = new int[]
			{
				0x3001
			};

		private static int[] m_NorthFrames = new int[]
			{
				0x3001,
				0x3002
			};

		private static int[] m_EastFrames = new int[]
			{
				0x3001,
				0x3003
			};

		private static int[] m_WestFrames = new int[]
			{
				0x3001,
				0x3004
			};

			if ( id > list[12291] )
				return false;

			if ( y == 24 && x >= 15 && x <= 16 )
				return null;

			if ( x == 21 && y >= 27 && y <= 28 )
				return null;
END
{
	# a pair for each side
	printf '%s 0\n' '0x3004 12 22' '0x3003 14 22' '0x3003 16 22' \
		'0x3004 18 22' '0x3002 12 30' '0x3001 12 32' '0x3003 14 30' \
		'0x3001 14 32'
	# walls with the openings that stay open
	for i in {13..18}; do
		echo "0x3001 $i 24 0"
	done
	for i in {25..30}; do
		echo "0x3001 21 $i 0"
	done
	# the edges of the towns
	for place in '9 40' '10 42' '39 42' '40 44' '100 20' '110 22' '20 92' \
		'200 40'; do
		echo "0x3004 $place 0"
		echo "0x3003 $((${place% *} + 2)) ${place#* } 0"
	done
} | statics
data[5]=$tmp/rules.cs
is rules "$(hung | sort -k 2n -k 3n)" "$W 11 42 0
$S 12 31 0
$W 13 22 0
$W 13 32 0
$W 14 24 0
$W 17 24 0
$S 21 26 0
$S 21 29 0
$W 40 42 0
$W 101 20 0"
data[5]=$rules
statics <<<"$W 14 24 0"

# with n file: run doorfill with another file in the place of data[n].
with() {
	local other=("${data[@]}")

	other[$1]=$2
	./doorfill "${other[@]}" <<<"$empty"
}

# broken n want: check that doorfill refuses standard input as data[n].
broken() {
	cat >"$tmp/broken"
	fails 1 "doorfill: $tmp/broken$2" with "$1" "$tmp/broken"
}
for i in 0 1 2 3 4 5; do
	fails 1 "doorfill: cannot open $tmp/none: No such file or directory" \
		with $i "$tmp/none"
done
truncate -s 77070335 "$tmp/short"
fails 1 "doorfill: $tmp/short: 393215 blocks, want 393216" \
	with 0 "$tmp/short"
truncate -s 4718591 "$tmp/short"
fails 1 "doorfill: $tmp/short: 393215 blocks, want 393216" \
	with 1 "$tmp/short"
broken 1 ": block 0 is past the end of ${data[2]}" \
	< <(le32 113 7 && tail -c +9 "${data[1]}")
broken 1 ": block 1 is past the end of ${data[2]}" \
	< <(le32 0 0 0 7 1 && tail -c +21 "${data[1]}")
broken 3 ': 1036287 bytes are the wrong size' < <(head -c -1 "${data[3]}")
for line in '|' '1701|#|0|12|5|5' '-1|#|0|12|5|5|0|' '16384|#|0|12|5|5|0|' \
	'1701|#|0|12|6144|5|0|' '1701|#|0|12|5|4096|0|'; do
	broken 4 ':2: want the type and the place of a door' <<<"3"$'\n'"$line"
done
fails 1 "doorfill: cannot read $tmp: Is a directory" with 5 "$tmp"
echo 'int x = 5;' >"$tmp/other.cs"
fails 1 "doorfill: $tmp/other.cs: want the list m_BritRegions of RunUO" \
	with 5 "$tmp/other.cs"
fails 1 "doorfill: cannot open $tmp/none: No such file or directory" \
	./doorfill "${data[@]}" "$tmp/none"
printf 'total 6144\nend\n' >"$tmp/world.txt"
fails 1 "doorfill: $tmp/world.txt: 6144 blocks, want 393216" \
	./doorfill "${data[@]}" "$tmp/world.txt"
fails 1 'doorfill: standard input: 6144 blocks, want 393216' \
	./doorfill "${data[@]}" <"$tmp/world.txt"
fails 1 'doorfill: cannot write standard output: No space left on device' \
	full ./doorfill "${data[@]}" <<<"$empty"

# hinges: the side with the hinges and the place of each door on Ocllo, in a world
# on standard input. All types are in groups of 16.
hinges() {
	awk -F '[ =]' '
		/^@=/ { type = "" }
		$1 == "type" { type = $2 }
		$1 == "loc" && type >= 1653 && type <= 1780 &&
		    $2 >= 3328 && $2 < 3840 && $3 >= 2304 && $3 < 3072 {
			side = int((type - 1653) % 16 / 2)
			print substr("WEWESNSN", side + 1, 1), $2, $3, $4
		}' | sort
}

# On the real map, both the rule and the list find the places of all doors of the
# demo. The list has all hinges on the right side.
rundir=../testdata/rundir
data=("$rundir/uogolddemo/"{map0,staidx0,statics0}.mul "$rundir/tiledata.mul" \
	"$tmp/doors.jsdata" "$rules")
demo=../testdata/demo/rundir/uogolddemo
../dynconv/dynconv -d "$demo/dynidx0.mul" "$demo/dynamic0.mul" "$tmp/demo.txt"
hinges <"$tmp/demo.txt" >"$tmp/want"
is demo "$(wc -l <"$tmp/want")" 68
./doorfill "${data[@]}" <<<"$empty" >"$tmp/doors.txt"
is 'count of the rule' "$(grep -c '^type=' "$tmp/doors.txt")" 1360
hinges <"$tmp/doors.txt" >"$tmp/found"
is 'places of the rule' "$(comm -3 <(cut -d ' ' -f 2- "$tmp/want" | sort) \
	<(cut -d ' ' -f 2- "$tmp/found" | sort))" $'\t3666 2639 0\n\t3738 2679 40'
is 'hinges of the rule' "$(comm -12 "$tmp/want" "$tmp/found" | wc -l)" 57
data[4]=../testdata/doors/data/js/jsdata/worldtemplates/felucca_doors.jsdata
./doorfill "${data[@]}" <<<"$empty" >"$tmp/doors.txt"
is 'count of the list' "$(grep -c '^type=' "$tmp/doors.txt")" 1865
is 'hinges of the list' \
	"$(comm -23 "$tmp/want" <(hinges <"$tmp/doors.txt"))" ''

finish doorfill
