#!/bin/bash
#
# scriptfill-test.sh: test scriptfill.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/files.sh
. ../scripts/files.sh
../scripts/testdata.sh cliloc rundir runuo || exit 1

usage='usage: scriptfill tiledata.mul regions.txt world.txt file.cfg ...'
fails 2 "$usage" ./scriptfill
fails 2 "$usage" ./scriptfill a b c
fails 2 "./scriptfill: invalid option -- 'x'"$'\n'"$usage" \
	./scriptfill -x a b c d

data=("$tmp/tiledata.mul" "$tmp/regions.txt" "$tmp/world.txt")

# cfg: write $tmp/a.cfg from standard input.
cfg() {
	cat >"$tmp/a.cfg"
}

# placed: what scriptfill places, with each object on a line.
placed() {
	./scriptfill "${data[@]}" "$tmp/a.cfg" | lines
}

container=0x200000
tile 1 0x20000 0 nodraw
tile 0x0E2E 0 10 'crystal ball'
tile 0x0E42 $container 255 chest
tile 0x0F6C 0 255 moongate
tile 0x108C 0 255 lever
tile 0x108E 0 255 lever
tile 0x1092 0 255 switch
tile 0x1093 0 255 lever
tile 0x1E5E 0 255 'bulletin board'
echo '1 100 100 10 10 -5 20 0 DUNGN_A 0 0 0 NONE' >"$tmp/regions.txt"
printf 'total 393216\nend\n' >"$tmp/world.txt"

# Objects have numbers in the order of the files. The server keeps the hidden
# ones to itself, and the others stay at their places.
printf '%s\r\n' '# a table' '' '0 0 0 3948 moongate @int gateID 0x10' \
	' 9 1 -128 - teleporter @loc dest 6143 4095 127' >"$tmp/a.cfg"
echo '1 1 0 0x0E2E orb' >"$tmp/b.cfg"
prints 'total 393216
block 0
@=D
id=1073741825
type=3948
cloc=0 0 0
loc=0 0 0
wom_var=int gateID 16
wom_scr=moongate 0
decayCount=255
@=D
id=1073741827
type=3630
cloc=1 1 0
loc=1 1 0
wom_scr=orb 0
decayCount=255
wom_var=int overloadedWeight 254
end

block 512
@=D
id=1073741826
type=1
cloc=9 1 -128
loc=9 1 -128
wom_var=loc dest 6143 4095 127
wom_scr=teleporter 0
stat=16
decayCount=255
end

end' ./scriptfill "${data[@]}" "$tmp/a.cfg" "$tmp/b.cfg"

# Each script counts its own variables. An obj is the number of the last object
# above with the script. The scripts of an object stand together.
cfg <<'END'
1 1 0 - a int n -5 str s om\ \\om @str own x\ y loc l 1 2 -3 + b + c int n 0x1F
2 1 0 - a obj o a
3 1 0 - b	obj o a  @obj p b
4 1 0 - a obj o a
5 1 0 - d lis one 1 str \+ lis none 0 int n 1
6 1 0 - d @lis l 4 int 0x10 loc 1 2 3 obj a lis 1 str x
7 1 0 - a + b @int n 1 + c
END
is variables "$(placed | sed 's/.* loc=//; s/ stat=.*//')" '1 1 0 '\
'wom_var=str own x\ y wom_scr=a 3 int n -5 str s om\ \\om loc l 1 2 -3 '\
'wom_scr=b 0 wom_scr=c 1 int n 31
2 1 0 wom_scr=a 1 obj o 1073741825
3 1 0 wom_var=obj p 1073741825 wom_scr=b 1 obj o 1073741826
4 1 0 wom_scr=a 1 obj o 1073741826
5 1 0 wom_scr=d 3 lis one 1 str \+ lis none 0 int n 1
6 1 0 wom_var=lis l 4 int 16 loc 1 2 3 obj 1073741828 lis 1 str x wom_scr=d 0
7 1 0 wom_scr=a 0 wom_scr=b 0 wom_scr=c 0 wom_var=int n 1'

# A switch or lever has the scripts that turn it behind the others. A chest is
# filled where the region has something for it.
cfg <<'END'
1 1 0 0x108C a + b
1 1 0 0x108E a
1 1 0 0x1092 a
1 1 0 0x1093 a
100 100 0 0x0E42 a
1 1 0 0x0E42 a
1 1 0 0x1E5E a
1 1 0 1 a
END
light='decayCount=255 wom_var=int overloadedWeight 254'
is types "$(placed | sed 's/ id=[0-9]*//')" "\
@=D type=4236 loc=1 1 0 wom_scr=a 0 wom_scr=b 0 wom_scr=4236 0 wom_scr=4238 0 \
decayCount=255
@=D type=4238 loc=1 1 0 wom_scr=a 0 wom_scr=4238 0 wom_scr=4236 0 decayCount=255
@=D type=4242 loc=1 1 0 wom_scr=a 0 wom_scr=4242 0 wom_scr=4241 0 decayCount=255
@=D type=4243 loc=1 1 0 wom_scr=a 0 wom_scr=4243 0 wom_scr=4245 0 decayCount=255
@=C type=3650 loc=1 1 0 wom_scr=a 0 decayCount=255
@=B type=7774 loc=1 1 0 wom_scr=a 0 decayCount=255
@=D type=1 loc=1 1 0 wom_scr=a 0 $light
@=C type=3650 loc=100 100 0 wom_scr=a 0 wom_scr=nodecay 0 home=100 100 0 \
wom_var=int overloadedWeight 254"

# object kind type x y z [property]: an object of a world.
object() {
	printf '%s\n' "@=$1" id=1 "type=$(($2))" "loc=$3 $4 $5" ${6:+"$6"}
}

# An area stands for every item of the type that the world has there, and for a
# switch or lever in its other position. People and what is in a container are
# left out.
{
	printf 'total 393216\nblock 0\n'
	object D 0x1092 16 8 0
	object C 0x1092 23 23 5
	object D 0x1092 15 8 0
	object D 0x1092 24 8 0
	object D 0x1092 16 7 0
	object D 0x1092 16 24 0
	object D 0x1093 17 8 0
	object D 0x1091 17 9 0
	object D 0x1092 18 8 0 cont=2
	object N 0x1092 19 8 0
	object D 0x1092 6144 8 0
	printf 'end\nend\n'
} >"$tmp/world.txt"
cfg <<'END'
16,8,8x16 0x1092 a str s x\ y + b
0 0 0 - c obj o b
END
is area "$(placed | sed 's/ id=[0-9]*//; s/ decayCount.*//')" "\
@=D type=1 loc=0 0 0 wom_scr=c 1 obj o 1073741827 stat=16
@=D type=4242 loc=16 8 0 wom_scr=a 1 str s x\\ y wom_scr=b 0 wom_scr=4242 0 \
wom_scr=4241 0
@=D type=4242 loc=17 9 0 wom_scr=a 1 str s x\\ y wom_scr=b 0 wom_scr=4242 0 \
wom_scr=4241 0
@=D type=4242 loc=23 23 5 wom_scr=a 1 str s x\\ y wom_scr=b 0 wom_scr=4242 0 \
wom_scr=4241 0"

# wrong want line ...: check that scriptfill stops at each of the lines.
wrong() {
	local line want=$1

	shift
	for line; do
		printf '%s\n' '1 1 0 - a' "$line" | cfg
		fails 1 "scriptfill: $tmp/a.cfg:2: $want" \
			./scriptfill "${data[@]}" "$tmp/a.cfg"
	done
}
wrong 'want a place on the map' x '1 1' '1 x 0 - a' '6144 1 0 - a' \
	'-1 1 0 - a' '1 4096 0 - a' '1 1 128 - a' '1 1 -129 - a' \
	'1 1 0 - a loc b' '1 1 0 - a loc b 1 1' '1 1 0 - a loc b 6144 1 0'
wrong 'want a type or -' '1 1 0' '1 1 0 x' '1 1 0 0 a' '1 1 0 -1 a' \
	'1 1 0 0x4000 a' '1 1 0 5x a' '1 1 0 5, a' '1 1 0 -- a'
wrong 'want an area such as 5432,1848,48x80' '1,1' '1,1,8 1 a' '1,1,8x 1 a' \
	'1, 1, 8x8 1 a'
wrong 'want a type' '1,1,8x8' '1,1,8x8 - a' '1,1,8x8 0x4000 a'
wrong 'want an area with an item of the type' '16,8,8x16 0x1090 a' \
	'0,0,8x8 0x1092 a' '6144,0,8x16 0x1092 a'
wrong 'want a script' '1 1 0 -' '1 1 0 1' '1 1 0 - +' '1 1 0 - a +' \
	'1 1 0 - a + + b' '1 1 0 - '\\
wrong 'want the name of a variable' '1 1 0 - a b' '1 1 0 - a int b 1 c'
wrong 'want a variable or +' '1 1 0 - a int b 1 int'\\ '1 1 0 - a b'\\
wrong 'want int, str, loc, obj or lis' '1 1 0 - a x b 1' '1 1 0 - a @ b 1' \
	'1 1 0 - a @@int b 1' '1 1 0 - a lis b 1 x 1'
wrong 'want a number' '1 1 0 - a int b' '1 1 0 - a int b x' \
	'1 1 0 - a int b 2147483648' '1 1 0 - a int b + c' \
	'1 1 0 - a lis b 1 int'
wrong 'want a string' '1 1 0 - a str b' '1 1 0 - a str b c'\\
wrong 'want the script of an object' '1 1 0 - a obj b'
wrong 'no object above has the script b' '1 1 0 - b obj c b'
wrong 'want the length of a list' '1 1 0 - a lis b' '1 1 0 - a lis b -1'
wrong 'want another item of the list' '1 1 0 - a lis b 1' \
	'1 1 0 - a lis b 2 int 1'

for i in 0 1 2 3; do
	files=("${data[@]}" "$tmp/b.cfg")
	files[i]=$tmp/none
	fails 1 "scriptfill: cannot open $tmp/none: No such file or directory" \
		./scriptfill "${files[@]}"
done
: >"$tmp/empty"
fails 1 "scriptfill: $tmp/empty: no regions" \
	./scriptfill "${data[0]}" "$tmp/empty" "${data[2]}" "$tmp/b.cfg"
fails 1 "scriptfill: $tmp/empty: the text is cut off" \
	./scriptfill "${data[@]:0:2}" "$tmp/empty" "$tmp/b.cfg"
fails 1 'scriptfill: cannot write standard output: No space left on device' \
	full ./scriptfill "${data[@]}" "$tmp/b.cfg"

# The tables and the teleporters of RunUO, against the scripts that they name.
rundir=../testdata/rundir
regions=$rundir/uogolddemo/regions.txt
runuo=../testdata/runuo
scripts=$rundir/scripts.wombat
make -s -C ../uopatch uortp || exit 1
../uopatch/uortp -x -i -d "$tmp" ../testdata/cliloc/3-0-8z.rtp 2>/dev/null
./decofill $rundir/{tiledata,itemres}.mul $regions "$tmp/cliloc.enu" \
	$runuo/Scripts/Items/Addons/*.cs data/decoration/*.cfg \
	$runuo/Data/Decoration/{Britannia,Felucca}/*.cfg >"$tmp/world.txt"
awk -f ./teleporters.awk data/scripts/*.cfg \
	$runuo/Scripts/Commands/GenTeleporter.cs \
	$runuo/Data/Decoration/{Britannia,Felucca}/*.cfg \
	>"$tmp/teleporters.cfg"
./scriptfill $rundir/tiledata.mul $regions "$tmp/world.txt" \
	data/scripts/*.cfg "$tmp/teleporters.cfg" | lines | sed 's/$/ /' \
	>"$tmp/all.txt"
is count "$(wc -l <"$tmp/all.txt")" 677
grep -o 'wom_scr=[^ ]*' "$tmp/all.txt" | cut -d = -f 2 | sort -u >"$tmp/names"
while read -r name; do
	[ -f "$scripts/$name.m" ] || echo "$name"
done <"$tmp/names" >"$tmp/lacks"
is 'scripts that rundir lacks' "$(cat "$tmp/lacks")" ''
is doubles "$(sed 's/.* loc=\([-0-9 ]*\) .*wom_scr=\([^ ]*\) .*/\1 \2/' \
	"$tmp/all.txt" | sort | uniq -d)" ''

# family script: the files of a script and of those that it inherits.
family() {
	local name=$1

	while [ -f "$scripts/$name.m" ]; do
		echo "$scripts/$name.m"
		name=$(sed -n 's/^inherits \(.*\);/\1/p' "$scripts/$name.m")
	done
}

# gives trigger: each script, and what an object has by its trigger.
gives() {
	local name

	while read -r name; do
		family "$name" | xargs -r sed -n \
			"/^trigger $1 /,/^}/s/^\t\([^\t]\)/\1/p" | sed -n '
			s/^setType(this, \(.*\));/type=\1/p
			s/^attachScript(this, "\(.*\)");/wom_scr=\1/p
			s/^setObjVar(this, "\([^"]*\)".*/wom_var=[a-z]* \1/p
			s/^\([^ ]*\) = .*/wom_scr='"$name"' [^=]* \1/p' |
			sed "s/^/$name /"
	done <"$tmp/names" | sort
}

# The server runs the trigger creation of a script when it makes an object, but
# not when it loads one. So the tables have what creation gives, except that the
# vents of a gas trap stay in sight and the portcullises are up.
comm -23 <(gives creation) <(gives objectloaded) >"$tmp/given"
is creation "$(wc -l <"$tmp/given") $(while read -r name want; do
	[[ $want != type=* ]] || want=type=$((${want#type=}))
	grep " wom_scr=$name " "$tmp/all.txt" | grep -v " $want "
done <"$tmp/given" | grep -v ' type=4\(412\|520\) .* wom_scr=trap_gas_\|'\
' type=178[12] .* isUp ')" '44 '
is portcullises "$(sed -n 's/.* loc=[0-9]* [0-9]* \([-0-9]*\) .* isUp 1 .*'\
' Q4YE \([-0-9]*\) int Q4W1 \([-0-9]*\) .*/\1 \3 \2/p' "$tmp/all.txt" |
	awk '{ n[$1 - $2, $2 - $3]++ } END { for (k in n) print k, n[k] }' \
		SUBSEP=' ')" '0 20 52'

# events script ...: the events that scripts handle in a loaded world, by
# themselves or by a script that they inherit.
events() {
	local name

	for name; do
		family "$name" | xargs -r grep -ho '^trigger [^{]*'
	done | grep -v creation | sort -u
}

# clashes type script ...: the events of the scripts of an object that the
# script of its type handles too. The server puts that script in front of the
# others, unless the object has it, and it could keep the events to itself.
clashes() {
	[[ " ${*:2} " != *" $1 "* ]] || return
	grep -q "^$1\$" "$tmp/scripted" || return
	comm -12 <(events "$1") <(events "${@:2}") | sed "s/^/$*: /"
}
grep -o '[0-9]*' $rundir/scripts/objscr.txt >"$tmp/scripted"
is clashes "$(awk '{
	for (i = 2; i <= NF; i++) {
		if ($i ~ /^type=/)
			s = substr($i, 6)
		else if ($i ~ /^wom_scr=/ && $i != "wom_scr=nodecay")
			s = s " " substr($i, 9)
	}
	print s
}' "$tmp/all.txt" | sort -u | while read -r -a names; do
	clashes "${names[@]}"
done)" ''

# places script: the places in a script.
places() {
	local x y z

	sed -n 's/.* = \(0x.*\);/\1/p' "$scripts/$1.m" |
		while IFS=, read -r x y z; do
			echo $((x)) $((y)) $((z))
		done
}

# The gates are where the script takes one.
is moongates "$(sed -n 's/^\([-0-9 ]*\) 0x0F6C .*/\1/p' \
	data/scripts/moongates.cfg)" "$(places moongate)"

# Teleporters lead away, by a variable or by their script.
{
	sed -n 's/.* loc=\([-0-9 ]*\) .* \(dest\|toLocation\) \([-0-9 ]*\) .*/\1 \3/p' \
		"$tmp/all.txt"
	for name in des1_ankh_tele_{1,2} \
		despise_teleporter_{one,two,three,four}; do
		sed -n "s/.* loc=\([-0-9 ]*\) .*wom_scr=$name .*/\1 $(
			)$(places "$name")/p" "$tmp/all.txt"
	done
} >"$tmp/ways"
is teleporters "$(wc -l <"$tmp/ways") $(
	)$(awk '($1 - $4) ^ 2 + ($2 - $5) ^ 2 < 9 && ($3 - $6) ^ 2 < 400' \
		"$tmp/ways")" '353 '

finish scriptfill
