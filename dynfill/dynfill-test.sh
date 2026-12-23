#!/bin/bash
#
# dynfill-test.sh: test dynfill.sh.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/files.sh
. ../scripts/files.sh

usage='usage: dynfill.sh [-l] [-o dir] [rundir]'
fails 2 "$usage" ./dynfill.sh a b
fails 2 "./dynfill.sh: illegal option -- x"$'\n'"$usage" ./dynfill.sh -x
fails 2 "./dynfill.sh: option requires an argument -- o"$'\n'"$usage" \
	./dynfill.sh -o

mkdir "$tmp/t"
prints '' env TMPDIR="$tmp/t" ./dynfill.sh -o "$tmp/new"
is 'the files that it leaves' "$(ls "$tmp/t")" ''
../dynconv/dynconv -d "$tmp/new/"{dynidx0,dynamic0}.mul "$tmp/new.txt"
is kinds "$(grep '^@=' "$tmp/new.txt" | sort | uniq -c | xargs)" \
	'32 @=B 5973 @=C 19892 @=D 1 @=G 5 @=S 265 @=W'
is numbers "$(grep '^id=' "$tmp/new.txt" | sort | uniq -d)" ''
is scripts "$(grep -c '^wom_scr=tut' "$tmp/new.txt")" 0
is decay "$(lines <"$tmp/new.txt" | grep '^@=[BCDW]' |
	grep -v ' decayCount=255\| home=')" ''
is 'homes elsewhere' "$(awk '
	/^loc=/ { place = substr($0, 5) }
	/^home=/ && substr($0, 6) != place' "$tmp/new.txt")" ''
# The server keeps the order of the scripts that stand together.
is order "$(lines <"$tmp/new.txt" | grep 'wom_scr=.* wom_var=.* wom_scr=')" ''

# places file: the type and the place of each object of a world on the map.
places() {
	lines <"$1" | sed -n '
		/ cont=/d
		s/^@=. .*\(type=[0-9]*\) .*\(loc=[-0-9 ]*\).*/\1 \2/p' | sort
}

# With -l, the world has what came after 1999 as well.
./dynfill.sh -l -o "$tmp/late"
../dynconv/dynconv -d "$tmp/late/"{dynidx0,dynamic0}.mul "$tmp/late.txt"
is 'kinds with -l' "$(grep '^@=' "$tmp/late.txt" | sort | uniq -c | xargs)" \
	'32 @=B 6070 @=C 23001 @=D 1 @=G 5 @=S 265 @=W'
is 'gone with -l' "$(comm -23 <(places "$tmp/new.txt") \
	<(places "$tmp/late.txt"))" ''

# Nobody can take what lies on the island, or its containers. What is loose
# weighs too much by its type: furniture, and the new sign of the counselors and
# its post.
is 'what the demo has' "$(lines <"$tmp/new.txt" | awk '
	/^@=[CDW]/ && !/ cont=/ && / loc=3[3-7][0-9][0-9] 2[3-9][0-9][0-9] / {
		n[/^@=[DW].* home=/ ? "at home" :
		    /^@=C.* overloadedWeight 254/ ? "too heavy" : "loose"]++
	}
	END { for (k in n) print n[k], k }' | sort)" \
	'148 too heavy
49 loose
662 at home'
is 'what stays in a container' "$(lines <"$tmp/new.txt" |
	grep ' cont=.*\( home=\| overloadedWeight 254\)')" ''

# The server fills those that stand empty in the demo, where it has goods for
# them. They belong to the town.
is 'what the server fills there' "$(lines <"$tmp/new.txt" | awk '
	/^@=C/ && / loc=3[3-7][0-9][0-9] 2[3-9][0-9][0-9] / && /=nodecay / {
		n[/=needsteal / ? "owned" : "free"]++
	}
	END { for (k in n) print n[k], k }')" '93 owned'

# island file: what a world has on the island of Ocllo, without what keeps an
# item at its place. An object that names the number of another gets its type and
# place there. Of a container, it is type and place alone.
island() {
	awk '
		NR == FNR {
			if (/^id=/)
				id = substr($0, 4)
			else if (/^(type|loc)=/)
				object[id] = object[id] "," $0
			next
		}
		/^block/ {
			x = int($2 / 512) * 8
			y = $2 % 512 * 8
			ocllo = x >= 3328 && x < 3840 && y >= 2304 && y < 3072
		}
		/^(decayCount|home)=/ || /^wom_var=int overloadedWeight / {
			next
		}
		/^cont=/ {
			$0 = "in" object[substr($0, 6)]
		}
		/ obj / {
			for (i = 3; i <= NF; i++)
				if ($(i - 2) == "obj" && $i in object)
					$i = object[$i]
		}
		ocllo' "$1" "$1" | lines | sed -E '
			s/^(@=C) .*( type=\w+).*( loc=\S+ \S+ \S+).*/\1\2\3/
			s/ (id|lastmob)=[0-9]+//g' | sort
}

# The island stays as it is in the demo, without the players, the people and
# animals and the scripts of the tutorial. The sign of the counselors at the
# bank becomes that of the bank, which gets a bounty board, and the counselors
# get theirs at another house.
demo=../testdata/demo/rundir/uogolddemo
../dynconv/dynconv -d "$demo/"{dynidx0,dynamic0}.mul |
	../dynutil/dynremap | ../dynutil/dynstrip -e PNE |
	sed '
		/^wom_scr=tut/d
		/^type=3026$/,/^end/ {
			s/3026/3084/
			s/Counselor.*/Bank\\ of\\ Ocllo/
		}' >"$tmp/demo.txt"
cat >"$tmp/more.txt" <<'END'
total 393216
block 234810
@=D
id=1
type=3026
cloc=3666 2512 0
loc=3666 2512 0
wom_var=str lookAtText Counselor's\ Guild
@=D
id=2
type=2968
cloc=3666 2512 0
loc=3666 2512 0
end

block 236347
@=B
id=3
type=7774
cloc=3688 2520 0
loc=3688 2520 0
wom_scr=bountyboard 0
end

end
END
../dynutil/dynmerge "$tmp/"{demo,more}.txt >"$tmp/want.txt"
same island <(island "$tmp/new.txt") <(island "$tmp/want.txt")

# What is wrong with a directory shows before the work starts.
: >"$tmp/file"
mkdir "$tmp/empty"
fails 1 "$(LC_ALL=C mkdir -p "$tmp/file" 2>&1)" \
	./dynfill.sh -o "$tmp/file" "$tmp/empty"
fails 1 "$(LC_ALL=C realpath -e "$tmp/none" 2>&1)" \
	./dynfill.sh -o "$tmp/other" "$tmp/none"
fails 1 'realpath: -: No such file or directory' ./dynfill.sh -o "$tmp/other" -
is 'what it leaves then' "$(find "$tmp" -name other)" ''
fails 1 "decofill: cannot open $tmp/empty/tiledata.mul: $(
	)No such file or directory" ./dynfill.sh -o "$tmp/other" "$tmp/empty"
is 'no save' "$(ls "$tmp/other")" ''

# A copy that lacks the files of draxinar/rundir takes them from its argument.
# It builds its programs, and works from another directory, through links, with
# names that are hard on a script, and in a language with another order of
# letters. In place of testdata.sh, a script writes down what it should fetch.
copy="$tmp/a: copy"
mkdir -p "$copy/testdata/cliloc"
cp -Rp ../{dynconv,dynfill,dynutil,lib,scripts,uopatch} "$copy"
for dir in dynconv dynfill dynutil lib uopatch; do
	make -s -C "$copy/$dir" clean
done
printf '#!/bin/sh\necho "$@" >../sets\n' >"$copy/scripts/testdata.sh"
cp -p ../testdata/cliloc/3-0-8z.rtp "$copy/testdata/cliloc"
ln -s "$PWD/../testdata/"{demo,doors,runuo} "$copy/testdata"
ln -s "$PWD/../testdata/rundir" "$tmp/-run"
ln -s "$copy/dynfill/dynfill.sh" "$tmp/link"
ln -s link "$tmp/fill"
cd "$tmp" || exit 1
# Another run has its turn to build, and a file is missing until it is done.
mv "$copy/dynfill/Makefile" .
exec 8<"$copy"
flock 8
{ sleep 1; mv Makefile "$copy/dynfill"; } &
exec 8<&-
language=$(locale -a | grep -im 1 '^en_US\.utf-*8$')
CDPATH=. LC_ALL=${language:-C} prints '' ./fill -- -run
same rundir out new
is 'the sets that it needs' "$(cat "$copy/sets")" 'cliloc demo doors runuo'
fails 1 "decofill: cannot open ../testdata/rundir/tiledata.mul: $(
	)No such file or directory" ./fill -o other
is 'the sets that it needs alone' "$(cat "$copy/sets")" \
	'cliloc demo doors runuo rundir'

# Without the texts of the signs it says why.
patch=testdata/cliloc/3-0-8z.rtp
truncate -s -1 "$copy/$patch"
fails 1 "uortp: cannot read ../$patch: damaged or cut short" \
	./fill -o other -- -run

finish dynfill.sh
