#!/bin/bash
#
# runuo2reg-test.sh: test runuo2reg.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/check.sh
. ../scripts/check.sh
../scripts/testdata.sh regions rundir || exit 1

# felucca: write a file with a facet around standard input.
felucca() {
	{
		echo '<?xml version="1.0" encoding="utf-8"?>'
		echo '<ServerRegions>'
		echo '<Facet name="Felucca">'
		cat
		echo '</Facet>'
		echo '</ServerRegions>'
	} >"$tmp/in.xml"
}

# regions name: check that the regions on standard input become the rows on
# descriptor 3, which are without the number and the columns around the name.
regions() {
	felucca
	is "$1" "$(./runuo2reg "$tmp/in.xml" 2>&1 | tail -n +2 | awk '
		{ $1 = $8 = $10 = $11 = $12 = $13 = $14 = ""; print }' |
		tr -s ' ' | sed 's/^ //; s/ $//')" "$(cat <&3)"
}

# broken line want: check that standard input is not converted.
broken() {
	felucca
	fails 1 "runuo2reg: $tmp/in.xml:$1: want $2" \
		mute ./runuo2reg "$tmp/in.xml"
}

usage='usage: runuo2reg Regions.xml'
fails 2 "$usage" ./runuo2reg
fails 2 "$usage" ./runuo2reg a b
fails 2 "./runuo2reg: invalid option -- 'o'"$'\n'"$usage" ./runuo2reg -o a
fails 1 "runuo2reg: cannot open $tmp/none: No such file or directory" \
	./runuo2reg "$tmp/none"
printf '<Facet name="Felucca">\0</Facet>' >"$tmp/zero.xml"
fails 1 "runuo2reg: $tmp/zero.xml: a zero byte" ./runuo2reg "$tmp/zero.xml"

felucca <<'END'
<region type="TownRegion" priority="50" name="Cove">
	<rect x="2200" y="1110" width="50" height="50" />
	<rect x="2200" y="1160" width="86" height="86" />
	<go x="2275" y="1210" z="0" />
	<region><rect x="2210" y="1115" width="9" height="8" />
		<logoutDelay active="false" /></region>
</region>
END
prints 'version 64207
    1  2210  1115     9     8  -127   127            0 SAFELO_COVE 0 0 0 0 0
    2  2200  1110    50    50  -127   127            0 CITY_COVE 0 0 0 0 0 Cove
    3  2200  1160    86    86  -127   127            0 CITY_COVE 0 0 0 0 0 Cove' \
	./runuo2reg "$tmp/in.xml"

# A dungeon is dark. The music is that of the region itself.
felucca <<'END'
<region type="DungeonRegion" name="Ice">
	<rect x="5668" y="130" width="220" height="138"/><music name="Dungeon9"/>
	<region><rect x="5700" y="140" width="9" height="8"/>
		<logoutDelay active="false"/></region>
</region>
<region name="A"><music name="valoriaships"/>
	<rect x="1" y="2" width="3" height="4"/></region>
END
prints 'version 64207
    1  5700   140     9     8  -127   127            0 SAFELO_ICE 0 0 0 0 0
    2  5668   130   220   138  -127   127            0 DUNGN_ICE 26 0 0 0 30 Ice
    3     1     2     3     4  -127   127            0 A 66 0 0 0 0 A' \
	./runuo2reg "$tmp/in.xml"

regions types <<'END' 3<<'WANT'
<region name="Cave 1"><rect x="1" y="2" width="3" height="4"/></region>
<region type="DungeonRegion" name="Ice"><rect x="1" y="2" width="3" height="4"/>
</region>
<region type="GreenAcres" name="A">
	<rect x="1" y="2" width="3" height="4"/></region>
<region type="GuardedRegion" name="B"><rect x="1" y="2" width="3" height="4"/>
</region>
<region type="Jail" name="Jail">
	<rect x="1" y="2" width="3" height="4"/></region>
<region type="NoHousingRegion" name="C"><rect x="1" y="2" width="3" height="4"/>
</region>
<region type="TownRegion" name="D">
	<rect x="1" y="2" width="3" height="4"/></region>
END
1 2 3 4 -127 127 CAVE_1 Cave 1
1 2 3 4 -127 127 DUNGN_ICE Ice
1 2 3 4 -127 127 HOUSING_NO_A A
1 2 3 4 -127 127 JUSTICE_B B
1 2 3 4 -127 127 NOSPELL_JAIL Jail
1 2 3 4 -127 127 HOUSING_NO_C C
1 2 3 4 -127 127 CITY_D D
WANT

regions guards <<'END' 3<<'WANT'
<region type="TownRegion" name="A"><rect x="1" y="2" width="3" height="4"/>
	<guards disabled="true"/></region>
<region type="TownRegion" name="B"><rect x="1" y="2" width="3" height="4"/>
	<guards disabled="false"/></region>
<region type="GuardedRegion" name="C"><rect x="1" y="2" width="3" height="4"/>
	<guards disabled="true"/></region>
<region type="TownRegion" name="D"><rect x="1" y="2" width="3" height="4"/>
	<guards/></region>
END
1 2 3 4 -127 127 TOWN_A A
1 2 3 4 -127 127 CITY_B B
1 2 3 4 -127 127 TOWN_C C
1 2 3 4 -127 127 CITY_D D
WANT

# A region has its own name, or else the one of the nearest region around it
# that has one. Without a type it needs its own, unless it is an inn.
regions names <<'END' 3<<'WANT'
<region name="A"><rune name="The Isle of A"/>
	<region type="NoHousingRegion"><rect x="1" y="1" width="1" height="1"/>
		<region type="Jail"><rect x="2" y="1" width="1" height="1"/>
			<rune name="Cells"/></region></region>
	<region><rect x="3" y="1" width="1" height="1"/></region>
</region>
<region type="GuardedRegion"><rect x="4" y="1" width="1" height="1"/></region>
END
2 1 1 1 -127 127 NOSPELL_A Cells
1 1 1 1 -127 127 HOUSING_NO_A A
4 1 1 1 -127 127 JUSTICE_
WANT

regions inns <<'END' 3<<'WANT'
<region name="A"><rect x="1" y="1" width="1" height="1"/>
	<region name="B"><rect x="2" y="1" width="1" height="1"/>
		<region><region><rect x="3" y="1" width="1" height="1"/>
			<logoutDelay active="false"/></region></region>
		<region name="C"><rect x="4" y="1" width="1" height="1"/>
			<logoutDelay active="false"/></region>
		<region name="D"><rect x="5" y="1" width="1" height="1"/>
			<logoutDelay active="true"/></region>
		<region><rect x="6" y="1" width="1" height="1"/></region>
		<region><rect x="8" y="1" width="1" height="1"/><logoutDelay/>
			<rune/></region>
	</region>
</region>
<region><rect x="7" y="1" width="1" height="1"/>
	<logoutDelay active="false"/></region>
END
3 1 1 1 -127 127 SAFELO_B
4 1 1 1 -127 127 C C
4 1 1 1 -127 127 SAFELO_C
5 1 1 1 -127 127 D D
2 1 1 1 -127 127 B B
1 1 1 1 -127 127 A A
7 1 1 1 -127 127 SAFELO_
WANT

for name in 'A Cabbage Field in Yew 1=CABBAGE_YEW_1' \
	'A Carrot Field in Yew=CARROT_YEW' 'A Cotton Field in Yew=COTTON_YEW' \
	'A Farm in Skara Brae=LIVESTK_SKARA_BRAE' \
	'A Field of Sheep in Yew 2=SHEEP_YEW_2' \
	'A Turnip Field in Yew=TURNIP_YEW' 'A Wheatfield in Yew=WHEAT_YEW' \
	'An Onion Field in Yew=ONION_YEW' "Buccaneer's Den=BUCDEN" \
	"Serpent's Hold=SERPHOLD" "Nujel'm=NUJELM" 'a-B_c=AB_C' \
	'abcdefghijklmnopqrstuvwxyz1234567890123='\
'ABCDEFGHIJKLMNOPQRSTUVWXYZ1234567890123'; do
	regions "the name ${name%=*}" \
		<<<"<region name=\"${name%=*}\"><rect x='1' y='1' width='1'
		height='1'/></region>" \
		3<<<"1 1 1 1 -127 127 ${name#*=} ${name%=*}"
done
regions rune <<'END' 3<<<'1 1 1 1 -127 127 CITY_A The Town of A'
<region type="TownRegion" name="A"><rune name="The Town of A"/>
	<rect x="1" y="1" width="1" height="1"/><rune name="Another"/></region>
END

# The heights of a region hold for its own rectangles that have none.
regions rectangles <<'END' 3<<'WANT'
<region name="A"><rect x="1" y="2" width="3" height="4"/>
	<zrange min="-20" max="39"/><rect x1="1" y1="2" x2="4" y2="6" zmin="5"/>
	<rect x="1" y="2" width="0" height="0" zmax="7"/>
	<region name="B"><rect x="1" y="2" width="3" height="4"/>
		<zrange max="9"/></region>
</region>
END
1 2 3 4 -127 9 B B
1 2 3 4 -20 39 A A
1 2 3 4 5 39 A A
1 2 0 0 -20 7 A A
WANT

regions 'the edge of the map' <<'END' 3<<'WANT'
<region name="A"><rect x="6144" y="0" width="9" height="9"/>
	<rect x="6143" y="4095" width="9" height="9"/>
	<rect x="0" y="4096" width="9" height="9"/></region>
END
6143 4095 9 9 -127 127 A A
WANT

cat >"$tmp/in.xml" <<'END'
<!-- <Facet name="Felucca"> --><Facet name="Trammel"><region name="A">
<rect x="1" y="1" width="1" height="1"/></region></Facet>
<Facet
	name = 'Felucca'><!-- <region>
	-- > --><region name="B>'" ><rect x="1"
y="1" width="1" height="1"/></region><region name="C"/></Facet>
<Facet name="Malas"><region name="D"><rect x="1" y="1" width="1" height="1"/>
</region></Facet>
END
prints "version 64207
    1     1     1     1     1  -127   127            0 B 0 0 0 0 0 B>'" \
	./runuo2reg "$tmp/in.xml"
echo '<Facet name="Felucca"/><Facet name="Malas"><region name="A"><rect x="1"
y="1" width="1" height="1"/></region></Facet>' >"$tmp/in.xml"
prints 'version 64207' ./runuo2reg "$tmp/in.xml"

echo '<Facet name="Trammel"></Facet>' >"$tmp/other.xml"
fails 1 "runuo2reg: $tmp/other.xml: there is no facet Felucca" \
	./runuo2reg "$tmp/other.xml"
broken 5 'the end of the comment' <<<$'\n<!-- <region>'
broken 4 'the end of the comment' <<<'<!--> <region>'
broken 5 'the end of the tag' <<<$'\n<region name="A>'
broken 4 'the end of the tag' <<<"<region name='>\"/Facet>"
broken 4 'an attribute' <<<'<region name>'
broken 4 'an attribute' <<<'<region name=A>'
broken 4 'an attribute' <<<"<region a'name=\"'>"
broken 5 'a value without & on one line' <<<$'\n<region name="A &amp; B">'
broken 5 'a value without & on one line' <<<$'<region name="A\nB">'
broken 4 'a known type of region' <<<'<region type="Region">'
broken 5 'a known type of region' <<<$'<region\ntype="Region">'
for value in '' x 1x '1 2' 32768 -32768; do
	broken 5 'a number of 16 bits' <<<"<region name='A'>
<rect x='$value' y='1' width='1' height='1'/>"
done
for tag in 'guards disabled="1"' 'logoutDelay active="False"'; do
	broken 4 'true or false' <<<"<region name='A'><$tag/>"
done
for tag in music 'music name=""' 'music name="Cove1"'; do
	broken 4 'the name of a known tune' <<<"<region name='A'><$tag/>"
done
for rect in 'y="1" width="1" height="1"' 'x="1" width="1" height="1"' \
	'x="1" y="1" height="1"' 'x="1" y="1" width="1"' \
	'x="-1" y="1" width="1" height="1"' \
	'x="1" y="-1" width="1" height="1"' \
	'x="1" y="1" width="-1" height="1"' \
	'x="1" y="1" width="1" height="-1"' \
	'x="1" y="1" width="32767" height="1"' \
	'x="1" y="1" width="1" height="32767"' \
	'x1="1" y1="1" x2="1"' 'x1="1" y1="1" y2="1"' \
	'x1="1" y1="1" x2="0" y2="1"' 'x1="1" x2="1" y2="1"'; do
	broken 4 'a rectangle' <<<"<region name='A'><rect $rect/>"
done
broken 6 'the lower height first' <<'END'
<region name="A">
<rect x="1" y="1" width="1" height="1" zmin="5" zmax="4"/>
</region>
END
broken 6 'the lower height first' <<'END'
<region name="A"><zrange min="5"/>
<rect x="1" y="1" width="1" height="1" zmax="4"/>
</region>
END
for name in '' "'" abcdefghijklmnopqrstuvwxyz12345678901234; do
	broken 5 'a name of 1 to 39 letters' \
		<<<$'<region name="'"$name"$'">\n</region>'
done
broken 6 'a name of 1 to 39 letters' <<'END'
<region name="A">
<rune name="abcdefghijklmnopqrstuvwxyz12345678901234"/>
</region>
END
broken 5 'the end of the region' <<<'<region name="A">'
echo '<Facet name="Felucca">' >"$tmp/in.xml"
fails 1 "runuo2reg: $tmp/in.xml:1: want the end of the facet" \
	mute ./runuo2reg "$tmp/in.xml"
# The server's regions have 146 rectangles of RunUO too, and the names say the
# same about them.
data=../testdata/regions/Data/Regions.xml
fails 1 'runuo2reg: cannot write standard output: No space left on device' \
	full ./runuo2reg $data
./runuo2reg $data >"$tmp/regions.txt"
is 'regions of RunUO' "$(wc -l <"$tmp/regions.txt")" 267
is 'regions of both' "$(awk '
	function meaning(name) {
		if (name ~ /^(CITY|JUSTICE)_|_JUSTICE_/)
			return "guards"
		if (name ~ /^(INN|SAFELO|TAVERN)_/)
			return "inn"
		sub(/(SMALL)?_.*/, "", name)
		return name
	}
	$1 == "version" { next }
	{ place = $2 " " $3 " " $4 " " $5 }
	NR == FNR { name[place] = $9; next }
	place in name {
		if (meaning($9) == meaning(name[place]))
			same++
		else
			print $9, name[place]
	}
	END { print same }' ../testdata/rundir/uogolddemo/regions.txt \
	"$tmp/regions.txt")" 146
is 'music of both' "$(awk '
	{ place = $2 " " $3 " " $4 " " $5 }
	NR == FNR { music[place] = $10; next }
	$10 != 0 && music[place] != 0 { n[$10 == music[place]]++ }
	END { print n[1], n[0] + 0 }' \
	../testdata/rundir/uogolddemo/regions.txt "$tmp/regions.txt")" '10 0'

finish runuo2reg
