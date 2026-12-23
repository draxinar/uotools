#!/bin/bash
#
# teleporters-test.sh: test teleporters.awk.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/check.sh
. ../scripts/check.sh
../scripts/testdata.sh runuo || exit 1

# table file ...: the table that comes from files in $tmp.
table() {
	(cd "$tmp" && awk -f "$OLDPWD/teleporters.awk" "$@")
}

# RunUO has a function for each map, and Britannia is on the first and the last
# one here.
printf '%s\r\n' 'using System;' '' 'public class TeleportersCreator' \
	'	public void CreateTeleporter( int xLoc, int yLoc )' \
	'		CreateTeleporter( new Point3D( xLoc, yLoc ) );' \
	'	public void CreateTeleportersMap( Map map )' \
	'		CreateTeleporter( 512, 1559, 0, 5394, 127, -5, map, true );' \
	'		//CreateTeleporter( 1, 2, 3, 4, 5, 6, map, false );' \
	'		DestroyTeleporter( 100, 200, 0, map );' \
	'		CreateTeleporter( 100, 200, 0, 300, 400, 7, map, false );' \
	'	public void CreateTeleportersMap2( Map map )' \
	'		CreateTeleporter( 101, 200, 0, 300, 400, 7, map, false );' \
	'	public void CreateTeleportersTrammel( Map map )' \
	'		CreateTeleporter( 102, 200, 0, 300, 400, 7, map, false );' \
	'	public void CreateTeleportersFelucca( Map map )' \
	'		CreateTeleporter( 103, 200, 0, 300, 400, 7, map, false );' \
	>"$tmp/source.cs"
prints '512 1559 0 - teleporter @loc dest 5394 127 -5
5394 127 -5 - teleporter @loc dest 512 1559 0
100 200 0 - teleporter @loc dest 300 400 7
103 200 0 - teleporter @loc dest 300 400 7' table source.cs

# The decoration has groups of places. Only teleporters count.
printf '%s\r\n' '# a dungeon' 'Teleporter 0x1BC3 (PointDest=(300, 400, -7))' \
	'1 2 -3' '4 5 6 // a remark' '' 'Static 0x1BC3 (PointDest=(1, 2, 3))' \
	'7 8 9' '' 'SkillTeleporter 0x1BC3 (PointDest=(1, 2, 3))' '10 11 12' \
	'' 'KeywordTeleporter 0x1BC3 (Substring=om om om; Range=0; '\
'PointDest=(500, 600, 20); Delay=0:0:1)' '13 14 15' '' \
	'KeywordTeleporter 0x1BC3 (PointDest=(500, 600, 20); Range=3; '\
'Substring=cross)' '16 17 18' >"$tmp/a b.cfg"
prints '1 2 -3 - teleporter @loc dest 300 400 -7
4 5 6 - teleporter @loc dest 300 400 -7
13 14 15 - kwdteleporter loc toLocation 500 600 20 str keyword om\ om\ om '\
'int range 0
16 17 18 - kwdteleporter loc toLocation 500 600 20 str keyword cross '\
'int range 3' table 'a b.cfg'

# A serpent pillar leads into an area.
printf '%s\r\n' 'SerpentPillar 0x233F (Word=doracron; '\
'DestStart=(5922, 2645); DestEnd=(6022, 2745))' '2983 2888 -5' '' \
	'Static 0x233F' '1 2 3' >"$tmp/pillars.cfg"
prints '2983 2888 -5 0x233F serpentpillar str word doracron '\
'loc first 5922 2645 0 loc last 6022 2745 0' table pillars.cfg

# ways 'place to place' ...: the teleporters that are left of some, each as its
# place and where it leads.
ways() {
	local way

	for way; do
		printf 'Teleporter 0x1BC3 (PointDest=(%s))\n%s\n\n' \
			"${way#* to }" "${way% to *}"
	done >"$tmp/ways.cfg"
	table own.cfg ways.cfg | sed 's/ - teleporter @loc dest / to /'
}
: >"$tmp/own.cfg"

# A later one takes the place of an earlier one.
is later "$(ways '1 2 3 to 100, 200, 0' '4 5 6 to 100, 200, 0' \
	'1 2 3 to 300, 200, 0' '1 2 4 to 100, 200, 0')" '1 2 3 to 300 200 0
4 5 6 to 100 200 0
1 2 4 to 100 200 0'

# RunUO's map is wider than the server's, and has more under Khaldun.
is map "$(ways '6143 1 0 to 1, 1, 0' '6144 1 0 to 1, 1, 0' \
	'1 1 0 to 6144, 1, 0' '2 1 0 to 6143, 1, 0' \
	'5403 1288 0 to 5881, 3818, 0' '5878 3817 -2 to 5402, 1289, 0')" \
	'6143 1 0 to 1 1 0
2 1 0 to 6143 1 0'

# Stairs and teleporters with a script of their own go first. A table can have
# others, and areas.
cat >"$tmp/own.cfg" <<'END'
# stairs of a dungeon
1000 1000 0 - dec_stairs
2000 1000 5 1 sha_teleporter + a
3000 1000 0 - teleporter @loc dest 1 1 0
3000 1100 0 - dec1_ft_five
3000,1200,8x8 0x1092 des1_ankh_tele_2
END
is own "$(ways '996 1000 0 to 1, 1, 0' '997 997 50 to 1, 1, 0' \
	'1003 1003 0 to 1, 1, 0' '1004 1000 0 to 1, 1, 0' \
	'1000 996 0 to 1, 1, 0' '1000 1004 0 to 1, 1, 0' \
	'1 1 0 to 2001, 999, 0' '3000 1000 0 to 1, 1, 0' \
	'3000 1100 0 to 1, 1, 0' '3000 1200 0 to 1, 1, 0')" \
	'996 1000 0 to 1 1 0
1004 1000 0 to 1 1 0
1000 996 0 to 1 1 0
1000 1004 0 to 1 1 0
3000 1000 0 to 1 1 0
3000 1100 0 to 1 1 0
3000 1200 0 to 1 1 0'

# Those of Wrong have scripts that know the way.
is Wrong "$(ways '1 1 0 to 5703, 639, 0' '2 1 0 to 5793, 527, 10' \
	'3 1 0 to 5690, 569, 25' '4 1 0 to 5829, 595, 0' \
	'5 1 0 to 5829, 595, 1')" '1 1 0 0x375A despise_teleporter_one
2 1 0 0x375A despise_teleporter_two
3 1 0 0x375A despise_teleporter_three
4 1 0 0x375A despise_teleporter_four
5 1 0 to 5829 595 1'

# RunUO's own files.
runuo=../testdata/runuo
awk -f ./teleporters.awk data/scripts/*.cfg \
	$runuo/Scripts/Commands/GenTeleporter.cs \
	$runuo/Data/Decoration/{Britannia,Felucca}/*.cfg >"$tmp/all.cfg"
is RunUO "$(cut -d ' ' -f 5 "$tmp/all.cfg" | sort | uniq -c | xargs)" \
	'2 despise_teleporter_four 5 despise_teleporter_one '\
'6 despise_teleporter_three 1 despise_teleporter_two 8 kwdteleporter '\
'4 serpentpillar 324 teleporter'

finish teleporters.awk
