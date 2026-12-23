#!/bin/bash
#
# decofill-test.sh: test decofill.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/files.sh
. ../scripts/files.sh
../scripts/testdata.sh cliloc rundir runuo || exit 1

usage='usage: decofill tiledata.mul itemres.mul regions.txt cliloc.enu '
usage+='[addon.cs ...] file.cfg ...'
fails 2 "$usage" ./decofill
fails 2 "$usage" ./decofill a b c d
fails 2 "./decofill: invalid option -- 'x'"$'\n'"$usage" \
	./decofill -x a b c d e

data=("$tmp/tiledata.mul" "$tmp/itemres.mul" "$tmp/regions.txt" \
	"$tmp/cliloc.enu")

# cfg: write $tmp/a.cfg from standard input.
cfg() {
	cat >"$tmp/a.cfg"
}

# placed: what decofill places, with each object on a line.
placed() {
	./decofill "${data[@]}" "$tmp/addon.cs" "$tmp/a.cfg" | lines
}

: >"$tmp/addon.cs"
container=0x200000
tile 0x0A28 0 1 candle
tile 0x0A97 $container 255 bookcase
tile 0x0A7D 0 255 bed
tile 0x0A7C 0 255 bed
tile 0x0A79 0 255 bed
tile 0x0A78 0 255 bed
tile 0x0C95 0 255 palm
tile 0x0E3C $container 255 crate
tile 0x0E75 $container 90 backpack
tile 0x0FB4 2 255 'sledge hammer'
tile 0x1093 0 255 lever
tile 0x1095 0 255 lever
tile 0x111B 0 255 spikes
tile 0x1125 0 255 mushroom
tile 0x11A0 0 255 spikes
tile 0x11AC 0 255 saw
tile 0x11B1 0 255 saw
tile 0x14EB 0x100000 255 map
tile 0x1E5E $container 255 'bulletin board'
tile 0x1E5F $container 255 'bulletin board'
tile 0x1F28 0 91 sign
tile 0x3735 0x1000000 0 ''
itemres 0x0C95 '20 3 50 5 40' '61 3 15 1 15' '7 0 1 0 1'
cat >"$tmp/regions.txt" <<'END'
version 64207
1 100 100 10 10 -5 20 0 CITY_A 5 0 0 0 0 A
2 105 100 10 10 -5 20 0 DocksOfA 5 0 0 0 0 NONE

3 300 100 10 10 -5 20 0 Justice_B 5 0 0 0 0
4 300 100 10 10 -5 20 0 INN_B 5 0 0 0 0 The Inn
5 500 100 -1 10 -5 20 0 INN_C 5 0 0 0 0 none
END
cliloc '1016044 Archer'\''s Guild' '7 a\b  c'

# Objects stand in the blocks of their places, in the order of the files.
printf '%s\r\n' '' 'Static 0x0A28' '1 1 0' '' '' 'Static 2600' ' 2 1 0 ' | cfg
cat >"$tmp/b.cfg" <<'END'
# lamps
Candle 0x0A28 (Light=Circle150; Hue=0x21;Unlit)
	9 1 0	// a remark
# more
0 1 -128

Static 0x0A28
6143 4095 127
END
printf '%s\n' 'Static 0x0A28' '3 1 0' >"$tmp/c.cs.x"
light='decayCount=255
wom_var=int overloadedWeight 254'
prints "total 393216
block 0
@=D
id=1073741825
type=2600
cloc=1 1 0
loc=1 1 0
home=1 1 0
$light
@=D
id=1073741826
type=2600
cloc=2 1 0
loc=2 1 0
home=2 1 0
$light
@=D
id=1073741828
type=2600
cloc=0 1 -128
loc=0 1 -128
hue=33
home=0 1 -128
$light
@=D
id=1073741830
type=2600
cloc=3 1 0
loc=3 1 0
home=3 1 0
$light
end

block 512
@=D
id=1073741827
type=2600
cloc=9 1 0
loc=9 1 0
hue=33
home=9 1 0
$light
end

block 393215
@=D
id=1073741829
type=2600
cloc=6143 4095 127
loc=6143 4095 127
home=6143 4095 127
$light
end

end" ./decofill "${data[@]}" "$tmp/a.cfg" "$tmp/b.cfg" "$tmp/c.cs.x"

# The text of a sign is its name, or the message with its number.
cfg <<'END'
Sign 0x1F28 (Name=to Buccaneer's Den)
1 1 0

LocalizedSign 0x1F28 (LabelNumber=7)
2 1 0
END
is text "$(placed)" "\
@=D id=1073741825 type=7976 loc=1 1 0 \
wom_var=str lookAtText to\\ Buccaneer's\\ Den home=1 1 0 decayCount=255
@=D id=1073741826 type=7976 loc=2 1 0 \
wom_var=str lookAtText a\\\\b\\ \\ c home=2 1 0 decayCount=255"

# A thing that RunUO makes from pieces has all four, whichever of them is listed.
# One of Static has those that are listed. A piece that is there already is left
# out. The source files are read first.
sed 's/$/\r/' >"$tmp/addon.cs" <<'END'
	public class RaftAddon : BaseAddon
	{
		public RaftAddon()
		{
			AddComponent( new AddonComponent( 0xA78 ), 0, 0, 0 );
			AddComponent( new AddonComponent( 0xA79 ), 0, 2, 0 );
			AddComponent( new AddonComponent( 0xA7C ), 3, 0, 0 );
			AddComponent( new AddonComponent( 0xA7D ), 3, 2, 0 );
		}
	}
	public class RaftDeed : BaseAddonDeed
	{
	}
END
cfg <<'END'
RaftAddon 0x0A78 (Hue=5)
1 1 0

RaftAddon 0x0A7D
12 3 0

Static 0x0A78
6 1 0
1 1 0

RaftAddon 0x0A78
6143 4095 0
END
# parts: what decofill places, each as its type and place.
parts() {
	placed | sed 's/.* type=\([0-9]*\) loc=\([-0-9 ]*\)/\1 \2/
		s/ *home=.*//' | sort -n -k 2 -k 3
}
prints "$(./decofill "${data[@]}" "$tmp/addon.cs" "$tmp/a.cfg")" \
	./decofill "${data[@]}" "$tmp/a.cfg" "$tmp/addon.cs"
is raft "$(parts)" '2680 1 1 0 hue=5
2681 1 3 0 hue=5
2684 4 1 0 hue=5
2685 4 3 0 hue=5
2680 6 1 0
2680 9 1 0
2681 9 3 0
2684 12 1 0
2685 12 3 0
2680 6143 4095 0'

# Pieces with types in a row have a counter. The base of all pieces has one too.
cat >"$tmp/addon.cs" <<'END'
public class AddonComponent : Item
	int itemID = ItemID;
public class PentagramAddon : BaseAddon
	int itemID = 0x0A78;
	int itemID = -1;
	int itemID = 0x4000;
	AddComponent( new AddonComponent( itemID++ ), -1, +1, 0 );
	AddComponent( new AddonComponent( itemID++ ), +1, -1, 0 );
	itemID = 0x0A7B;
	AddComponent( new LocalizedAddonComponent( ++itemID, 1021126 ), 5, 5, 5 );
public class CraneAddon : BaseAddon
	int itemID = 0x0A7C;
	AddComponent( new AddonComponent( ++itemID ), 0, 0, 0 );
	AddComponent( new CraneComponent( 0x0C95 ), 0, 2, 0 );
	AddComponent( new CraneComponent( 0x1F28 ), 0, x, 0 );
	AddComponent( new CraneComponent( 0x1F28 ), 2147483647, 0, 0 );
	AddComponent( m_Crane, 0, 3, 0 );
END
cfg <<'END'
PentagramAddon 0x0A79
10 10 5

CraneAddon 0x0A7D
20 10 0

AnkhWest 0x1F28
30 10 0
END
is counter "$(parts)" '2680 8 12 5
2681 10 10 5
2685 20 10 0
3221 20 12 0 r=20 3 50 5 50 r=61 3 15 1 15 r=7 0 1 0 1
7976 30 10 0'

# Two things have no class with their pieces.
tile 0x1E5C 0 255 ankh
tile 0x1E5D 0 255 ankh
tile 0x1065 0 255 loom
tile 0x1066 0 255 loom
cfg <<'END'
AnkhNorth 0x1E5D
1 1 0

LoomEastAddon 0x1066
9 1 0
END
is others "$(parts)" '7773 1 1 0
7772 2 1 0
4197 8 1 0
4198 9 1 0'

# What nobody sees is left out, and so is what the client lacks. Types 0 and 1
# stand for hidden traps and for what RunUO builds from pieces of other types.
cfg <<'END'
FlameSpurtTrap 0x1
1 1 0

WaterVatSouth 0x0
1 1 0

Spawner 0x1F28 (Spawn=rat; Count=5)
1 1 0

Teleporter 0x1F28
1 1 0

KeywordTeleporter 0x1F28 (Keyword=2)
1 1 0

SkillTeleporter 0x1F28
1 1 0

Static 0x1F29
1 1 0

Static 0x4000
1 1 0

Static 0x3735
2 1 0
END
is hidden "$(placed)" "@=D id=1073741825 type=14133 loc=2 1 0 home=2 1 0 $(
	)${light/$'\n'/ }"

# Containers and bulletin boards have a kind of their own. Weapons and maps are
# plain items.
cfg <<'END'
Static 0x1F28
1 1 0

Static 0x1E5E
2 1 0

Static 0x1E5F
3 1 0

Static 0x0E75
4 1 0

Static 0x0FB4
5 1 0

Static 0x14EB
6 1 0
END
is kinds "$(placed)" "@=D id=1073741825 type=7976 loc=1 1 0 home=1 1 0 decayCount=255
@=B id=1073741826 type=7774 loc=2 1 0 decayCount=255
@=B id=1073741827 type=7775 loc=3 1 0 decayCount=255
@=C id=1073741828 type=3701 loc=4 1 0 ${light/$'\n'/ }
@=D id=1073741829 type=4020 loc=5 1 0 home=5 1 0 decayCount=255
@=D id=1073741830 type=5355 loc=6 1 0 home=6 1 0 decayCount=255"

# A lever that is listed in both positions stands there in the first of them.
cfg <<'END'
Static 0x1095
1 1 0
2 1 0

Static 0x1093
1 1 0
1 1 5
END
is lever "$(parts)" '4243 1 1 5
4245 1 1 0
4245 2 1 0'

# What would block a door is left out. What one can walk through may be there,
# and so may another door.
tile 0x0866 0x20000040 255 gate
tile 0x0868 0x20000040 255 gate
tile 0x0864 0x40 255 fence
cfg <<'END'
DarkWoodGate 0x0866 (Facing=WestCW)
1 1 0

Static 0x0864
1 1 -16
1 1 -15
1 1 15
1 1 16
2 1 0

Static 0x0A28
1 1 4

DarkWoodGate 0x0868 (Facing=EastCCW)
1 1 5
END
is door "$(parts)" '2148 1 1 -16
2148 1 1 16
2150 1 1 0
2152 1 1 5
2600 1 1 4
2148 2 1 0'

# A fruit tree has all the resources of its type.
cfg <<'END'
Static 0x0C95
1 1 0
END
is tree "$(placed)" '@=D id=1073741825 type=3221 loc=1 1 0 '\
'r=20 3 50 5 50 r=61 3 15 1 15 r=7 0 1 0 1 home=1 1 0 decayCount=255'

# Spikes have their own place, around which they hurt, and all traps the mark
# for the spell Magic Untrap.
cfg <<'END'
SpikeTrap 0x111B
1 1 -5

SpikeTrap 0x11A0
2 1 0

SawTrap 0x11AC
3 1 0

SawTrap 0x11B1
4 1 0

MushroomTrap 0x1125
5 1 0
END
is traps "$(placed | sed 's/.* loc=//; s/ home=.*//')" \
	'1 1 -5 wom_scr=4379 1 loc Q4VS 1 1 -5 wom_var=int isTrapped 1
2 1 0 wom_scr=4512 1 loc Q4VS 2 1 0 wom_var=int isTrapped 1
3 1 0 wom_var=int isTrapped 1
4 1 0 wom_var=int isTrapped 1
5 1 0'

# A crate is filled where a region has something for it, and in a town it
# belongs to somebody. The far edges of a region count. A bookcase is filled
# anywhere.
cfg <<'END'
Static 0x0E3C
104 100 0
105 100 0
110 110 20
111 110 20
115 110 0
116 110 0
115 111 0
115 110 21
115 110 -6
300 100 -5
310 110 0
499 100 0

Static 0x0A97
600 1 0
600 110 0
END
is filled "$(placed | sed 's/.* loc=//; s/wom_[a-z]*=//g')" \
	'104 100 0 decayCount=255
105 100 0 home=105 100 0 nodecay 0 needsteal 0 int overloadedWeight 254
110 110 20 home=110 110 20 nodecay 0 needsteal 0 int overloadedWeight 254
111 110 20 home=111 110 20 nodecay 0 int overloadedWeight 254
115 110 0 home=115 110 0 nodecay 0 int overloadedWeight 254
116 110 0 decayCount=255
115 111 0 decayCount=255
115 110 21 decayCount=255
115 110 -6 decayCount=255
300 100 -5 home=300 100 -5 nodecay 0 needsteal 0 int overloadedWeight 254
310 110 0 home=310 110 0 nodecay 0 needsteal 0 int overloadedWeight 254
499 100 0 decayCount=255
600 1 0 home=600 1 0 nodecay 0 int overloadedWeight 254
600 110 0 home=600 110 0 nodecay 0 int overloadedWeight 254'

# wrong line want text: check that decofill stops at a line of a file.
wrong() {
	printf %b "$3" | cfg
	fails 1 "decofill: $tmp/a.cfg:$1: want $2" \
		./decofill "${data[@]}" "$tmp/a.cfg"
}
head='a type of RunUO and the type of an item'
wrong 1 "$head" 'Static\n'
wrong 1 "$head" 'Static x\n'
wrong 1 "$head" 'Static -5\n'
wrong 1 "$head" 'Static 0xA28x\n'
wrong 4 "$head" 'Static 0xA28\n1 1 0\n\n2 1 0\n'
for hue in '' x -5 65536; do
	wrong 1 'a number up to 65535 after Hue=' \
		"Static 0xA28 (Unlit; Hue=$hue)\n"
done
wrong 1 'the number of a message after LabelNumber=' \
	'Static 0xA28 (LabelNumber=x)\n'
wrong 1 'the number of a message after LabelNumber=' \
	'Static 0xA28 (LabelNumber=8)\n'
for place in '1 1' '1 x 0' '6144 1 0' '-1 1 0' '1 4096 0' '1 -1 0' '1 1 128' \
	'1 1 -129' 'Static 0xA28'; do
	wrong 2 'a place on the map' "Static 0xA28\n$place\n"
done

# with n file: run decofill with another file in the place of data[n].
with() {
	local other=("${data[@]}")

	other[$1]=$2
	./decofill "${other[@]}" "$tmp/a.cfg"
}

# broken n want: check that decofill refuses standard input as data[n].
broken() {
	cat >"$tmp/broken"
	fails 1 "decofill: $tmp/broken$2" with "$1" "$tmp/broken"
}
cfg </dev/null
size='bytes are the wrong size'
broken 0 ": 1035100 $size" < <(head -c 1035100 "${data[0]}")
broken 0 ": 1036287 $size" < <(head -c 1036287 "${data[0]}")
cut=': the file is cut off'
broken 1 "$cut" </dev/null
broken 1 "$cut" < <(head -c -1 "${data[1]}")
broken 1 "$cut" < <(head -c $((0x0C95 * 4 + 4 + 98)) "${data[1]}")
broken 1 "$cut" < <(le32 -1)
broken 1 ': 1 bytes after the last type' < <(cat "${data[1]}" && echo)
broken 2 ':1: want a number after version' <<<'version x'
region='1 100 100 10 10 -5 20 0 CITY_A 5 0 0'
echo "$region" >"$tmp/region.txt"
prints $'total 393216\nend' with 2 "$tmp/region.txt"
for line in "${region% 0}" "1 x${region#1 100}" "1 32768${region#1 100}" \
	"${region/-5/-32769}" "${region% CITY*}" \
	"${region/A/$(printf %035d 0)}"; do
	broken 2 ':1: want a region' <<<"$line"
done
broken 2 ':2: want a region' <<<"version 64207"$'\n'"$region 0"
broken 2 ':2: want a region' <<<"$region"$'\nversion 64206'
broken 2 ':1: a zero byte' < <(printf '%s\0x\n' "$region")
old=': want a cliloc file of client 3.0.8z or later'
broken 3 "$old" </dev/null
broken 3 "$old" < <(le32 2 | head -c 3)
broken 3 "$old" <<<'FORM....DATA'
for n in -1 10 13; do
	broken 3 "$cut" < <(head -c "$n" "${data[3]}")
done

for i in 0 1 2 3; do
	fails 1 "decofill: cannot open $tmp/none: No such file or directory" \
		with $i "$tmp/none"
done
for name in none none.cs; do
	fails 1 "decofill: cannot open $tmp/$name: No such file or directory" \
		./decofill "${data[@]}" "$tmp/a.cfg" "$tmp/$name"
done
fails 1 'decofill: cannot write standard output: No space left on device' \
	full ./decofill "${data[@]}" "$tmp/a.cfg"

# A regions.txt of version 64206 or without a version has three numbers where
# a later one has five.
printf 'Static 0x0E3C\n1 1 0\n' | cfg
for version in 'version 64206' ''; do
	printf '%s\n1 0 0 5 5 -5 5 0 INN 0 0 0 7 8 The Inn\n' "$version" \
		>"$tmp/old.txt"
	is "regions of '$version'" \
		"$(with 2 "$tmp/old.txt" | grep -c nodecay)" 1
done

# The server attaches a script that fills a container or grows fruit to the same
# types. The basket 0x0B19 has one too, but tiledata.mul has nothing on it.
rundir=../testdata/rundir
runuo=../testdata/runuo
data=("$rundir"/{tiledata,itemres}.mul "$tmp/inn.txt" "$tmp/cliloc.enu")
echo '1 0 0 200 200 -5 5 0 INN 0 0 0 Inn' >"$tmp/inn.txt"
for ((i = 0; i < 0x4000; i++)); do
	printf 'Static %d\n%d %d 0\n\n' $i $((i % 128)) $((i / 128))
done | cfg
placed >"$tmp/all.txt"

# types pattern: the types for which a line of all.txt has the pattern.
types() {
	sed -n "/$1/s/.* type=\([0-9]*\) .*/\1/p" "$tmp/all.txt" | sort
}

# scripted name: the types whose script inherits one with such a name.
grep -o '[0-9]*' "$rundir/scripts/objscr.txt" | sort >"$tmp/objscr"
scripted() {
	grep -l "^inherits $1;" "$rundir"/scripts.wombat/[0-9]*.m |
		sed 's/.*\///; s/\.m//' | sort | comm -12 - "$tmp/objscr"
}
is containers "$(types nodecay)" "$(scripted 'fill.*' | grep -v '^2841$')"
is trees "$(types ' r=')" "$(scripted fruittree)"

# The scripts look for the same names of regions.
grep -ho 'isInArea("[a-z]*"' "$rundir"/scripts.wombat/fill*.m |
	cut -d '"' -f 2 | sort -u >"$tmp/areas"
awk '{ print $9 }' "$rundir/uogolddemo/regions.txt" | sort -u |
	cat "$tmp/areas" - | awk 'NF {
		print NR, 2 * NR, 1, 0, 0, 0, 0, 0, $1, 0, 0, 0
	}' >"$tmp/inn.txt"
{ echo Static 0x0E3C && awk '{ print $2, 1, 0 }' "$tmp/inn.txt"; } | cfg
placed | sed -n '/nodecay/s/.* home=\([0-9]*\) .*/\1/p' >"$tmp/got"
awk 'NR == FNR { area[$1]; next }
	{
		for (a in area)
			if (index(tolower($9), a) == 1) { print $2; next }
	}' "$tmp/areas" "$tmp/inn.txt" >"$tmp/want"
same areas "$tmp/got" "$tmp/want"

# RunUO's own files and those of data, with the messages of client 3.0.8z.
make -s -C ../uopatch uortp || exit 1
../uopatch/uortp -x -i -d "$tmp" ../testdata/cliloc/3-0-8z.rtp 2>/dev/null
data[2]=$rundir/uogolddemo/regions.txt
./decofill "${data[@]}" $runuo/Scripts/Items/Addons/*.cs \
	data/decoration/*.cfg $runuo/Data/Decoration/{Britannia,Felucca}/*.cfg |
	lines >"$tmp/all.txt"

# count pattern: how many lines of all.txt have the pattern.
count() {
	grep -c "$1" "$tmp/all.txt"
}
is RunUO "$(count '^@=D') items, $(count '^@=C') containers, \
$(count '^@=B') boards, $(count nodecay) filled, $(count needsteal) owned, \
$(count ' r=') trees, $(count lookAtText) with a text" \
	'20199 items, 6022 containers, 14 boards, 3479 filled, 2121 owned, '\
'64 trees, 131 with a text'
is homes "$(count '^@=D.* home='), $(grep -v nodecay "$tmp/all.txt" |
	grep -c '^@=[BC].* home=')" '20199, 0'
# The trigger creation of the two scripts sets the place and the mark.
is 'traps of RunUO' "$(types isTrapped | uniq)" \
	"$(types '^@=' | uniq | comm -12 - <(scripted 's[a-z]*trap'))"
is spikes "$(types Q4VS | uniq)" \
	"$(types '^@=' | uniq | comm -12 - <(scripted spiketrap))"
is 'their place' \
	"$(grep -c '^	Q4VS = getLocation(this);$' \
	"$rundir/scripts.wombat/spiketrap.m")" 1

finish decofill
