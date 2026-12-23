#!/bin/bash
#
# dynfill.sh [-l] [-o dir] [rundir]: make a world with all of Britannia, as it
# was early in 1999, or with -l also with what came later. It is the save of the
# 1998 demo, which has only the island of Ocllo, and what the tools of this
# directory add to it. The new save goes to dir, or else to out. The map and the
# types of items are those of the server whose files are in rundir, or else
# those of draxinar/rundir.

set -euo pipefail
shopt -s extglob
# Of two teleporters at one place the later one counts, so the files have the
# same order in every language.
export LC_ALL=C

usage() {
	echo 'usage: dynfill.sh [-l] [-o dir] [rundir]' >&2
	exit 2
}

# These files of RunUO's decoration have what came after 1999: the champions,
# the orc caves, the star room, Khaldun and the quests, and in skara the ferry.
later='_champion*|_orccave|_star*|khaldun*|*quest|skara'
out=out
while getopts lo: c; do
	case $c in
	l) later= ;;
	o) out=$OPTARG ;;
	*) usage ;;
	esac
done
shift $((OPTIND - 1))
[ $# -le 1 ] || usage

sets=(cliloc demo doors runuo)
if [ $# -eq 1 ]; then
	rundir=$(realpath -e -- "$1")
else
	rundir=../testdata/rundir
	sets+=(rundir)
fi
mkdir -p -- "$out"
out=$(realpath -e -- "$out")
map=$rundir/uogolddemo
demo=../testdata/demo/rundir/uogolddemo
runuo=../testdata/runuo
doors=../testdata/doors/data/js/jsdata/worldtemplates/felucca_doors.jsdata

cd "$(dirname "$(readlink -f "$0")")"
../scripts/testdata.sh "${sets[@]}"

# Runs take turns to build the tools.
flock .. make -s
flock .. make -s -C ../dynconv
flock .. make -s -C ../dynutil
flock .. make -s -C ../uopatch uortp

tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
trap 'exit 1' HUP INT TERM

# keep: let every item stay for good. A thing on the ground gets a home there,
# so that nobody takes it or uses it up. A home would keep players from what is
# in a container, so that gets a weight which is too much for anyone.
keep() {
	awk '
		/^(@=|end$)/ {
			if (kind ~ /^@=[BCDW]/)
				print "decayCount=255"
			if (kind ~ /^@=[DW]/ && !inside)
				print "home=" place
			if (kind == "@=C" && !inside)
				print "wom_var=int overloadedWeight 254"
			kind = $0
			inside = 0
		}
		/^loc=/ { place = substr($0, 5) }
		/^cont=/ { inside = 1 }
		{ print }'
}

# The players, creatures and eggs of the demo go, with most of its people. So do
# the scripts of its tutorial. Its counselors have the house of the bank, so
# their sign, the one of its type, becomes that of the bank.
../dynconv/dynconv -d $demo/{dynidx0,dynamic0}.mul |
	../dynutil/dynremap | ../dynutil/dynstrip -e PNE |
	sed -e '/^wom_scr=tut/d' -e 's/^type=3026$/type=3084/' \
	    -e "s/Counselor's.*/Bank\\\\ of\\\\ Ocllo/" |
	keep >"$tmp/demo.txt"

# Most files of the patch belong to a client that is missing here.
said=$(../uopatch/uortp -xi -d "$tmp" ../testdata/cliloc/3-0-8z.rtp 2>&1) ||
	[ -e "$tmp/cliloc.enu" ] || {
	echo "$said" >&2
	exit 1
}

# The empty containers of the demo become decoration too, so that the server
# fills them like those of other towns.
awk -F = '
	$1 == "@" { kind = $2 }
	$1 == "id" { id = $2 }
	$1 == "type" { type = $2 }
	$1 == "cont" { out[id]; out[$2] }
	$1 == "loc" && kind == "C" && NR > FNR && !(id in out) {
		printf "Container 0x%04X\n%s\n\n", type, $2
	}' "$tmp/"{demo,demo}.txt >"$tmp/containers.cfg"
./decofill "$rundir/"{tiledata,itemres}.mul "$map/regions.txt" \
	"$tmp/cliloc.enu" "$tmp/containers.cfg" >"$tmp/containers.txt"

files=("$runuo"/Data/Decoration/{Britannia,Felucca}/!($later).cfg)
if [ -n "$later" ]; then
	# without the ferry: its words, signs with their posts, boats and walkway
	awk '
		/^[A-Za-z]/ {
			ferry = /Substring=cross|=Skara Brae Ferry|0x2710/ ||
			    /0x0B98|0x3E[9A-D][0-9A-F]/
		}
		!ferry' $runuo/Data/Decoration/Britannia/skara.cfg \
		>"$tmp/skara.cfg"
	files+=("$tmp/skara.cfg")
fi
./decofill "$rundir/"{tiledata,itemres}.mul "$map/regions.txt" \
	"$tmp/cliloc.enu" $runuo/Scripts/Items/Addons/*.cs \
	data/decoration/*.cfg "${files[@]}" >"$tmp/decoration.txt"
awk -f ./teleporters.awk data/scripts/*.cfg \
	$runuo/Scripts/Commands/GenTeleporter.cs "${files[@]}" \
	>"$tmp/teleporters.cfg"
./scriptfill "$rundir/tiledata.mul" "$map/regions.txt" \
	"$tmp/decoration.txt" data/scripts/*.cfg "$tmp/teleporters.cfg" \
	>"$tmp/scripts.txt"
./treefill "$map/"{staidx0,statics0}.mul "$rundir/"{tiledata,itemres}.mul \
	>"$tmp/trees.txt"
./signfill "$tmp/cliloc.enu" data/signs.cfg $runuo/Data/signs.cfg \
	>"$tmp/signs.txt"

# The island has what is left of the demo, its signs and what has a script. An
# opening gets a door if nothing else stands there, so the doors come last.
ocllo=3328,2304,512x768
../dynutil/dynmerge "$tmp/"{containers,demo,scripts,signs}.txt >"$tmp/base.txt"
../dynutil/dynmerge -e $ocllo "$tmp/"{base,decoration,trees}.txt \
	>"$tmp/world.txt"
./doorfill "$map/"{map0,staidx0,statics0}.mul "$rundir/tiledata.mul" \
	$doors $runuo/Scripts/Misc/DoorGenerator.cs "$tmp/world.txt" \
	>"$tmp/doors.txt"
../dynutil/dynmerge -e $ocllo "$tmp/"{world,doors}.txt >"$tmp/all.txt"

../dynconv/dynconv -e "$tmp/all.txt" "$out/"{dynidx0,dynamic0}.mul
