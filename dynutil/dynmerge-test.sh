#!/bin/bash
#
# dynmerge-test.sh: test dynmerge.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/check.sh
. ../scripts/check.sh

usage='usage: dynmerge [-e x,y,WxH] in.txt ...'
fails 2 "$usage" ./dynmerge
for area in '' 1 1,2,3 1,2,3x 1,2,3x4y 1,2x3,4 ,2,3x4 -1,2,3x4 \
	1,2,99999999999x4; do
	fails 2 "$usage" ./dynmerge -e "$area" a b
done
fails 2 "./dynmerge: invalid option -- 'x'"$'\n'"$usage" ./dynmerge -x a b

# world name: write $tmp/name.txt, a world of four blocks, with the objects on
# standard input.
world() {
	{ echo total 4 && cat && printf 'end\n\nend\n'; } >"$tmp/$1.txt"
}

# left arg ...: the numbers that the objects had which dynmerge leaves of files
# in $tmp.
left() {
	local f

	for f in "$tmp/"*.txt; do
		awk '{ print } sub(/^id=/, "was=")' "$f" >"$tmp/was/${f##*/}"
	done
	(cd "$tmp/was" && "$dynmerge" "$@") | sed -n 's/^was=//p' | tr '\n' ' '
}
dynmerge=$PWD/dynmerge
mkdir "$tmp/was"

# Blocks keep their order, and in a block the first file comes first. The next
# object of the server comes after the new numbers.
world a <<'END'
next 1073741900
block 1
@=D
id=1073741825
type=10
loc=8 0 0
END
world b <<'END'
block 0
@=N
id=2
type=11
loc=1 0 0
name=a	b
end

block 1
@=D
id=1073741827
type=12
loc=8 0 0
wom_var=str bookPage00 one
	two
end

block 3
@=D
id=1073741828
type=10
loc=24 0 0
END
prints 'total 4
block 0
@=N
id=2
type=11
loc=1 0 0
name=a	b
end

block 1
@=D
id=1073741825
type=10
loc=8 0 0
@=D
id=1073741827
type=12
loc=8 0 0
wom_var=str bookPage00 one
	two
end

block 3
@=D
id=1073741828
type=10
loc=24 0 0
end

end' ./dynmerge "$tmp/a.txt" "$tmp/b.txt"

# The same thing at the same place is left out with what is in it, whatever its
# kind. A thing with a script that one can see, such as 5, keeps all others from
# its place that one can see. A corpse goes, so what is there stays. What is in a
# container has no place. Things that no one sees, such as 6, can lie at one place
# and have different scripts.
world a <<'END'
block 0
@=D
id=1
type=10
loc=1 1 0
@=D
id=2
type=10
loc=1 1 0
@=C
id=3
type=20
loc=2 2 0
@=D
id=4
type=30
loc=40 60 0
cont=3
@=D
id=5
type=40
loc=3 3 0
wom_scr=trap 0
@=D
id=6
type=1
loc=4 4 0
wom_scr=trap 0
@=X
id=7
type=8198
loc=5 5 0
wom_scr=corpse 0
END
world b <<'END'
block 0
@=C
id=11
type=10
loc=1 1 0
@=C
id=12
type=31
loc=40 60 0
cont=11
@=D
id=13
type=31
loc=40 60 0
cont=12
@=D
id=14
type=11
loc=1 1 0
@=D
id=15
type=10
loc=1 1 1
@=D
id=16
type=30
loc=40 60 0
@=C
id=17
type=21
loc=2 2 0
@=D
id=18
type=30
loc=40 60 0
cont=17
@=D
id=19
type=41
loc=3 3 0
@=D
id=20
type=41
loc=4 4 0
@=D
id=21
type=41
loc=4 4 0
@=D
id=22
type=41
loc=5 5 0
@=D
id=23
type=10
loc=1 1 -1
@=D
id=24
type=1
loc=4 4 0
wom_scr=trap 1 int armed 1
@=D
id=25
type=1
loc=4 4 0
@=D
id=26
type=1
loc=4 4 0
wom_scr=trap 0
wom_scr=traps 0
@=D
id=27
type=1
loc=4 4 0
wom_scr=tra 0
@=D
id=28
type=1
loc=3 3 0
wom_scr=trap 0
END
is 'what is there twice' "$(left a.txt b.txt)" \
	'1 2 3 4 5 6 7 14 15 16 17 18 20 21 22 23 26 27 28 '
is 'a third file' "$(left a.txt b.txt b.txt)" \
	'1 2 3 4 5 6 7 14 15 16 17 18 20 21 22 23 26 27 28 '

# Contents can come before what they are in.
world b <<'END'
block 0
@=D
id=22
type=30
loc=40 60 0
cont=23
@=C
id=23
type=31
loc=40 60 0
cont=24
@=C
id=24
type=20
loc=2 2 0
END
is 'contents that come first' "$(left a.txt b.txt)" '1 2 3 4 5 6 7 '

# The server drops what is in a container that the save lacks.
world b <<'END'
block 0
@=D
id=22
type=30
loc=40 60 0
cont=23
@=C
id=23
type=31
loc=40 60 0
cont=99
@=D
id=24
type=30
loc=40 60 0
END
is 'contents of nothing' "$(left b.txt)" '24 '

# People and items leave each other alone. A person is the same as another one
# with the same body and name, and of the same account.
world a <<'END'
block 0
@=P
id=1
type=400
loc=1 1 0
acct=5 0
name=Ann
wom_scr=pc 0
@=N
id=2
type=401
loc=2 2 0
name=Eve
@=D
id=1073741829
type=402
loc=2 2 0
wom_scr=lever 0
END
world b <<'END'
block 0
@=D
id=1073741830
type=1653
loc=1 1 0
wom_scr=door 0
@=D
id=1073741831
type=400
loc=1 1 0
@=P
id=11
type=400
loc=1 1 0
acct=5 0
name=Ann
wom_scr=pc 0
@=P
id=12
type=400
loc=1 1 0
acct=5 1
name=Ann
@=P
id=13
type=400
loc=1 1 0
acct=5 0
name=Bob
@=N
id=14
type=401
loc=2 2 0
name=Eve
@=N
id=15
type=401
loc=2 2 0
@=N
id=16
type=402
loc=2 2 0
name=Eve
END
is 'people' "$(left a.txt b.txt)" \
	'1 2 1073741829 1073741830 1073741831 12 13 15 16 '
is 'items first' "$(left b.txt a.txt)" \
	'1073741830 1073741831 11 12 13 14 15 16 1073741829 '

# With -e, an area is left to the first file: here x 8 to 15 and y 16 to 23.
world a <<'END'
block 0
@=D
id=1
type=10
loc=8 16 0
END
world b <<'END'
block 0
@=D
id=2
type=11
loc=8 16 0
@=C
id=3
type=11
loc=15 23 0
@=D
id=4
type=12
loc=0 0 0
cont=3
@=D
id=5
type=11
loc=7 16 0
@=D
id=6
type=11
loc=8 15 0
@=D
id=7
type=11
loc=16 16 0
@=D
id=8
type=11
loc=8 24 0
@=D
id=9
type=11
loc=8 16 0
cont=8
@=N
id=10
type=400
loc=9 17 0
@=P
id=11
type=400
loc=9 17 0
END
is 'an area' "$(left -e 8,16,8x8 a.txt b.txt)" '1 5 6 7 8 9 11 '

# What refers to an object that is left out gets the number of what is there
# instead. For something in a container, or in an area that is left to the first
# file, it gets 0.
world a <<'END'
block 0
@=D
id=1073741825
type=20
loc=1 1 0
@=C
id=1073741826
type=21
loc=2 2 0
@=D
id=1073741827
type=22
loc=2 2 0
wom_scr=lever 0
@=D
id=1073741828
type=23
loc=9 9 0
END
world b <<'END'
block 0
@=C
id=1073741828
type=21
loc=2 2 0
@=D
id=1073741827
type=30
cont=1073741828
@=D
id=1073741826
type=24
loc=2 2 0
@=D
id=1073741825
type=31
loc=8 16 0
@=D
id=1073741829
type=32
loc=3 3 0
wom_var=lis a 4 obj 1073741828 obj 1073741827 obj 1073741826 obj 1073741825
END
prints 'wom_var=lis a 4 obj 1073741826 obj 0 obj 1073741827 obj 0' \
	grep lis <(./dynmerge -e 8,16,8x8 "$tmp/a.txt" "$tmp/b.txt")

# Of two that are the same at one place, it gets the number of the first.
world a <<'END'
block 0
@=D
id=1073741825
type=20
loc=1 1 0
@=D
id=1073741826
type=20
loc=1 1 0
END
world b <<'END'
block 0
@=D
id=1073741827
type=20
loc=1 1 0
@=D
id=1073741828
type=21
loc=1 1 0
wom_var=obj target 1073741827
END
prints 'wom_var=obj target 1073741825' \
	grep target <(./dynmerge "$tmp/a.txt" "$tmp/b.txt")

# A single file only gets new numbers.
world a <<'END'
block 0
@=N
id=1073741823
wom_var=obj a 2147483647
@=D
id=2147483647
END
prints 'total 4
block 0
@=N
id=1
wom_var=obj a 1073741826
@=D
id=1073741826
end

end' ./dynmerge "$tmp/a.txt"

# An object whose number is 0, or missing, or that of an earlier one, gets one
# as well. A reference to such a number is one to the first object with it.
world a <<'END'
block 0
@=C
id=1073741831
type=20
@=C
id=1073741831
type=21
@=D
type=22
wom_var=obj a 1073741831
@=E
@=N
id=0
wom_var=obj a 0
END
prints 'total 4
block 0
@=C
id=1073741825
type=20
@=C
id=1073741826
type=21
@=D
id=1073741827
type=22
wom_var=obj a 1073741825
@=E
id=1073741828
@=N
id=5
wom_var=obj a 0
end

end' ./dynmerge "$tmp/a.txt"

# Items and people share one count, and the numbers of items have a bit more.
# Each file has the new numbers all over. The number of an object that the file
# lacks, such as 5, becomes 0.
world a <<'END'
block 0
@=C
id=1073741825
loc=0 0 0
wom_var=obj a 1073741825
@=N
id=2
loc=0 0 0
@=D
id=1073741828
END
world b <<'END'
block 0
@=D
id=1073741825
loc=9 9 0
cont=1073741826
@=C
id=1073741826
loc=9 9 0
@=N
id=3
loc=9 9 0
@=P
id=4
loc=9 9 0
attackedby=1073741825 1 2
attacking=1073741825 1 2
corpitem=1073741825 1073741825
corpitem=1 5
followObjs=1073741825 1073741826 1073741825
followObjs= 1073741825  1073741826	1073741825
frnd=1073741825
frndallw=1073741825
home=4 4 4
homeInfo=1073741825 1073741825 1073741825
lastcont=1073741825
lastmob=4
link=1073741825
master=4
multicomponent=1073741825
multislave=1073741826
npcInfo2=1073741825 1073741825
owner=1073741825
savedriding=4
sid=4
hue=1073741825
name=1073741825
wom_var=int a 1073741825
wom_var=int lockedContainer 1073741826
wom_var=int lockedContainers 1073741826
wom_var=str lockedContainer 1073741826
wom_var=str a obj\ b\ 1073741825
wom_var=ust a 1073741825
wom_var=loc a 1073741825 1073741825 1073741825
wom_var=obj a 1073741825
wom_var=obj a -1
wom_var=lis a 8 int 1073741825 obj 1073741825 lis 2 str obj\ 4 obj 4 loc 4 4 4 non obj 5 ust 4 obj 4
wom_scr=a 0
wom_scr=a 4 int b 4 obj c 4 lis d 1 obj 1073741826 obj e 4
wom_scr=a 1 obj this 1073741825 obj that 1073741825
END
world c <<'END'
block 0
@=D
id=1073741826
loc=7 7 0
wom_scr=a 1 obj this 1073741826
@=D
id=1073741830
loc=7 7 0
wom_var=obj a 1073741826
END
./dynmerge "$tmp/a.txt" "$tmp/b.txt" "$tmp/c.txt" >"$tmp/out.txt"
cat >"$tmp/want.txt" <<'END'
total 4
block 0
@=C
id=1073741825
loc=0 0 0
wom_var=obj a 1073741825
@=N
id=2
loc=0 0 0
@=D
id=1073741827
@=D
id=1073741828
loc=9 9 0
cont=1073741829
@=C
id=1073741829
loc=9 9 0
@=N
id=6
loc=9 9 0
@=P
id=7
loc=9 9 0
attackedby=1073741828 1 2
attacking=1073741828 1 2
corpitem=1073741825 1073741828
corpitem=1 0
followObjs=1073741828 1073741829 1073741825
followObjs= 1073741828  1073741829	1073741825
frnd=1073741828
frndallw=1073741828
home=4 4 4
homeInfo=1073741825 1073741825 1073741828
lastcont=1073741828
lastmob=7
link=1073741825
master=7
multicomponent=1073741828
multislave=1073741829
npcInfo2=1073741825 1073741825
owner=1073741828
savedriding=7
sid=7
hue=1073741825
name=1073741825
wom_var=int a 1073741825
wom_var=int lockedContainer 1073741829
wom_var=int lockedContainers 1073741826
wom_var=str lockedContainer 1073741826
wom_var=str a obj\ b\ 1073741825
wom_var=ust a 1073741825
wom_var=loc a 1073741825 1073741825 1073741825
wom_var=obj a 1073741828
wom_var=obj a -1
wom_var=lis a 8 int 1073741825 obj 1073741828 lis 2 str obj\ 4 obj 7 loc 4 4 4 non obj 0 ust 4 obj 7
wom_scr=a 0
wom_scr=a 4 int b 4 obj c 7 lis d 1 obj 1073741829 obj e 7
wom_scr=a 1 obj this 1073741828 obj that 1073741825
@=D
id=1073741832
loc=7 7 0
wom_scr=a 1 obj this 1073741832
@=D
id=1073741833
loc=7 7 0
wom_var=obj a 1073741832
end

end
END
same 'new numbers' "$tmp/out.txt" "$tmp/want.txt"

sed 's/^total 4/total 5/' "$tmp/a.txt" >"$tmp/other.txt"
fails 1 "dynmerge: $tmp/other.txt: 5 blocks, but $tmp/a.txt has 4" \
	./dynmerge "$tmp/a.txt" "$tmp/other.txt"
fails 1 "dynmerge: cannot open $tmp/none: No such file or directory" \
	./dynmerge "$tmp/a.txt" "$tmp/none"
fails 1 'dynmerge: cannot write standard output: No space left on device' \
	full ./dynmerge "$tmp/a.txt" "$tmp/b.txt"

finish dynmerge
