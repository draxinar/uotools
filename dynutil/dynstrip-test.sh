#!/bin/bash
#
# dynstrip-test.sh: test dynstrip.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/check.sh
. ../scripts/check.sh

usage='usage: dynstrip -e kinds [in.txt]
       dynstrip -p [in.txt]
       dynstrip -c access.list [-v] [-m max] [in.txt]'

# usage arg ...: dynstrip rejects its arguments.
usage() {
	fails 2 "$usage" ./dynstrip "$@"
}

usage
usage "$tmp/in.txt"
usage -e PN -p
usage -e ''
usage -e PQ
usage -e P,N
usage -p a b
usage -p -v
usage -p -m 3
usage -c list -m 0
usage -c list -m -1
usage -c list -m 3x
usage -c list -m ''
usage -c list -m 99999999999
fails 2 "./dynstrip: invalid option -- 'x'"$'\n'"$usage" ./dynstrip -x

# left option ...: the numbers of the objects that dynstrip leaves in in.txt.
left() {
	./dynstrip "$@" "$tmp/in.txt" | sed -n 's/^id=//p' | tr '\n' ' '
}

# Removing kinds of objects, with what is in them. A reference to one becomes 0.
cat >"$tmp/in.txt" <<'END'
total 6144
next 1073741900
block 0
@=P
id=1
loc=3328 2304 0
@=C
id=2
cont=1
@=D
id=3
cont=2
@=N
id=4
loc=3328 2304 0
@=D
id=5
loc=3329 2304 0
wom_var=obj creatorId 1
wom_var=str bookPage00 one
	id=6
end

block 1
end

block 2
@=n
id=7
loc=3328 2320 0
end

block 3
@=D
id=8
loc=3328 2328 0
end

end
END
cat >"$tmp/want.txt" <<'END'
total 6144
next 1073741900
block 0
@=D
id=5
loc=3329 2304 0
wom_var=obj creatorId 0
wom_var=str bookPage00 one
	id=6
end

block 1
end

block 3
@=D
id=8
loc=3328 2328 0
end

end
END
prints "$(cat "$tmp/want.txt")" ./dynstrip -e PN "$tmp/in.txt"
./dynstrip -e PN <"$tmp/in.txt" >"$tmp/out.txt"
same 'standard input' "$tmp/out.txt" "$tmp/want.txt"
is 'without players' "$(left -e P)" '4 5 7 8 '
is 'without containers' "$(left -e C)" '1 4 5 7 8 '
is 'without eggs' "$(left -e E)" '1 2 3 4 5 7 8 '

# A house has items of all kinds on it, but no people and animals. An object of
# each kind is numbered by its place in the alphabet.
{
	printf '%s\n' 'total 6144' 'block 0' @=D id=99 'loc=3328 2304 0' \
		multislave=99
	for kind in 2:B 3:C 4:D 5:E 7:G 13:M 14:N 19:S 23:W 24:X 26:Z; do
		printf '%s\n' "@=${kind#*:}" "id=${kind%:*}" 'loc=3328 2304 0'
	done
	printf 'end\nend\n'
} >"$tmp/in.txt"
all=' 99 2 3 4 5 7 13 14 19 23 24 26 '
is 'all kinds but players' " $(left -e P)" "$all"
for kind in 2:B 3:C 4:D 5:E 7:G 13:M 14:N 19:S 23:W 24:X 26:Z; do
	want=${all/ ${kind%:*} / }
	[ "$kind" != 4:D ] || want=${want/ 99 / }
	is "without the kind ${kind#*:}" " $(left -e "${kind#*:}")" "$want"
done
is 'what is on a house' "$(left -p)" '99 2 3 4 23 24 26 '

# Of two objects with one number the server keeps the first, so what refers to
# that number belongs to the first. The server drops the second itself.
cat >"$tmp/in.txt" <<'END'
total 6144
block 0
@=P
id=1
loc=3328 2304 0
@=C
id=2
cont=1
@=D
id=3
cont=2
end

block 1
@=D
id=2
loc=3328 2312 0
end

end
END
is 'two objects with one number' "$(left -p)" '1 2 3 '

# A world with a player, 1, and all that can be a player's. dynstrip finds 65522
# in the list for the number 1.
cat >"$tmp/in.txt" <<'END'
total 6144
block 0
@=P
id=1
acct=5 0
name=Ann
playage=50
loc=3328 2304 0
@=C
id=2
cont=1
@=D
id=3
cont=2
wom_var=lis whatIUnlock 3 int 1 obj 43 obj 97
@=D
id=4
cont=2
wom_scr=shipclaim 1 obj shipobj 71
@=D
id=71
cont=4
multitype=slave
multislave=71
multicomponent=71
multicomponent=72
@=D
id=72
cont=4
multitype=component
multislave=71
end

block 1
@=N
id=10
loc=3329 2312 0
master=1
wom_var=obj lastFriend 1
@=D
id=11
cont=10
@=N
id=20
loc=3330 2312 0
wom_var=lis myBoss 1 obj 1
@=C
id=21
cont=20
@=N
id=30
loc=3331 2312 0
@=D
id=31
cont=30
@=N
id=32
cont=30
wom_var=lis myBoss 1 obj 1
wom_var=int isInStables 1
@=X
id=80
loc=3332 2312 0
wom_var=obj controller 1
@=D
id=81
cont=80
@=X
id=82
loc=3332 2312 0
wom_var=obj controller 10
@=D
id=90
loc=3333 2312 0
wom_var=obj controller 1
@=E
id=91
loc=3333 2312 0
@=D
id=97
loc=3334 2312 0
wom_scr=lockdown 0
@=D
id=98
type=1
loc=3328 2304 0
wom_scr=comprobe 2 obj recipient 1 lis Q56Q 1 lis 2 str murderReport int 5
@=D
id=99
type=1
loc=3328 2304 0
wom_scr=comprobe 2 obj recipient 10 lis Q56Q 1 lis 2 str murderReport int 5
@=D
id=92
type=1
loc=0 0 0
wom_scr=bountyinfo 6 obj this 92 obj subject 1 int bounty 500 int Q454 0
@=D
id=93
type=1
loc=0 0 0
wom_scr=bountyinfo 6 obj this 93 obj subject 10 int bounty 500 int Q454 0
@=D
id=94
loc=3334 2312 0
wom_scr=magepuzzle 1 obj subject 1
end

block 3
@=D
id=40
loc=3330 2330 0
multitype=slave
mtypeid=100
multislave=40
multicomponent=40
multicomponent=41
multicomponent=42
multicomponent=43
multicomponent=45
wom_var=lis vendors 1 obj 60
@=D
id=41
loc=3331 2331 4
multitype=component
multislave=40
wom_var=obj creatorId 1
@=D
id=42
loc=3331 2330 7
multitype=component
multislave=40
@=D
id=43
loc=3332 2331 7
multitype=component
multislave=40
@=D
id=44
loc=3340 2330 7
multislave=40
@=D
id=45
loc=3342 2330 7
@=C
id=50
loc=3331 2330 7
@=D
id=51
cont=50
@=D
id=52
loc=3331 2330 6
@=D
id=53
loc=3331 2329 7
@=D
id=54
loc=3331 2329 7
wom_scr=lockdown
@=D
id=55
loc=3331 2329 7
wom_scr=lockdowns 0
@=D
id=56
loc=3331 2328 7
wom_scr=lockdown 0
@=D
id=49
loc=3328 2330 0
wom_scr=lockdown 0
@=D
id=58
loc=3334 2331 7
wom_scr=lockdown 0
@=D
id=46
loc=3339 2330 7
wom_scr=lockdown 0
@=D
id=47
loc=3341 2330 7
wom_scr=lockdown 0
@=D
id=48
loc=3340 2331 7
wom_scr=lockdown 0
@=D
id=65522
loc=3347 2315 7
@=N
id=57
loc=3331 2330 7
@=S
id=60
loc=3331 2330 7
wom_var=obj owner 1
@=C
id=61
cont=60
end

end
END
house='40 41 42 43 44 45 50 51 52 54 58 46 47 48 60 61'
is 'players and what is theirs' "$(left -p)" \
	"1 2 3 4 71 72 20 21 30 31 32 80 81 98 92 $house "

# list line ...: write access.list, with a password in place of each PW.
pw=0123456789abcdef:$(printf %064d 7)
list() {
	printf '%s\n' "${@//PW/$pw}" >"$tmp/access.list"
}

# The player goes with all that. The key also fits 97, an item of the world.
list 'ann PW 5 0 0'
prints "$(cat "$tmp/in.txt")" ./dynstrip -c "$tmp/access.list" "$tmp/in.txt"
list 'bob PW 7 0 0'
is 'without the player' "$(left -c "$tmp/access.list")" \
	'10 11 30 31 82 90 91 97 99 93 94 53 55 56 49 65522 57 '

# A house stays although nothing tells whose it is.
./dynstrip -e P "$tmp/in.txt" | sed '/creatorId/d' >"$tmp/house.txt"
mv "$tmp/house.txt" "$tmp/in.txt"
is 'a house without an owner' "$(left -p)" "$house "

# The tent 10 is a roof with nothing below. The castle 20 has walls around a yard,
# and a part of it is in the chest 13. What stands in the two is the players',
# high or low: 13, 25 and 26. So are 31 to 34, which are locked down beside the
# walls. 14 and 30 stand outside, and 27 is a creature.
#
# The part 40 lacks its house, and 41 and 42 stand on it, as 45 and 46 do on 44,
# whose number for the house is that of an egg. The house 50 is one that the
# server built for a camp.
cat >"$tmp/in.txt" <<'END'
total 6144
block 0
@=D
id=10
type=1
loc=3329 2305 0
wom_scr=housedecay
mtypeid=112
multislave=10
multicomponent=10
multicomponent=11
multicomponent=12
@=D
id=11
loc=3328 2304 20
multislave=10
@=D
id=12
loc=3330 2306 20
multislave=10
@=C
id=13
loc=3329 2306 0
@=D
id=15
cont=13
@=D
id=24
loc=9 9 0
cont=13
multislave=20
@=C
id=14
loc=3331 2306 0
end

block 1
@=D
id=20
type=1
loc=3332 2315 0
mtypeid=126
multislave=20
multicomponent=20
multicomponent=21
multicomponent=22
multicomponent=23
multicomponent=24
multicomponent=11
@=D
id=21
loc=3330 2313 7
multislave=20
@=D
id=22
loc=3334 2313 7
multislave=20
@=D
id=23
loc=3330 2317 7
multislave=20
@=D
id=25
loc=3331 2314 0
@=C
id=26
loc=3333 2316 40
wom_scr=lockdown 0
@=N
id=27
loc=3331 2315 0
@=D
id=30
loc=3335 2315 0
@=D
id=31
loc=3335 2315 0
wom_scr=lockdown 0
@=D
id=32
loc=3329 2315 0
wom_scr=lockdown 0
@=D
id=33
loc=3332 2312 0
wom_scr=lockdown 0
@=D
id=34
loc=3332 2318 0
wom_scr=lockdown 0
end

block 2
@=D
id=40
loc=3330 2322 5
multislave=99
@=D
id=41
loc=3330 2322 0
@=D
id=42
loc=3330 2322 5
@=D
id=43
loc=3331 2322 5
@=D
id=44
loc=3334 2322 5
multislave=47
@=D
id=45
loc=3334 2322 0
@=D
id=46
loc=3334 2322 5
@=E
id=47
loc=3334 2323 0
end

block 3
@=D
id=50
type=1
loc=3329 2329 0
wom_scr=poi_cleanup 0
wom_scr=housedecay
multislave=50
multicomponent=50
multicomponent=51
@=D
id=51
loc=3329 2330 5
multislave=50
@=C
id=52
loc=3329 2330 5
end

end
END
is 'what stands in a tent, a yard and a camp' "$(left -p)" \
	'10 11 12 13 15 24 20 21 22 23 25 26 31 32 33 34 40 41 42 44 45 46 47 '

# Characters 1 to 9 of some accounts. Ann keeps the three that have played
# longest, or have the first slots. Cat is gone.
cat >"$tmp/in.txt" <<'END'
total 6144
block 0
@=P
id=1
acct=5 0
name=Low
playage=9
@=P
id=2
acct=5 1
name=High
playage=10
@=P
id=3
acct=5 2
name=Late
playage=9
@=P
id=4
acct=5 3
name=New
playage=9
@=P
id=5
acct=5 4
name=
playage=99
@=P
id=6
acct=0 0
name=Bob
playage=1
@=P
id=7
acct=9 0
name=Cat"\é
playage=99
@=P
id=8
acct=4000000000 0
name=Dan
playage=1
@=P
id=9
acct=-1 0
name=Eve
playage=1
@=C
id=10
cont=9
@=D
id=11
cont=10
end

end
END
list 'ann PW 5 0 0' '' 'bob the 2nd PW 0 3 0 bob: b' \
	' dan	PW	4000000000 0 0 a name of thirty-one characters'
is 'five of an account' "$(left -c "$tmp/access.list")" '1 2 3 4 6 8 '
is 'three of an account' "$(left -c "$tmp/access.list" -m 3)" '1 2 3 6 8 '
is 'two of an account' "$(left -c "$tmp/access.list" -m 2)" '1 2 6 8 '
./dynstrip -v -c "$tmp/access.list" -m 2 "$tmp/in.txt" 2>"$tmp/err" >"$tmp/out"
cat >"$tmp/want" <<'END'
dynstrip: character 5 "" of account 5 goes: it has no name
dynstrip: character 3 "Late" of account 5 goes: its account has enough others
dynstrip: character 4 "New" of account 5 goes: its account has enough others
dynstrip: character 7 "Cat"\??" of account 9 goes: its account is gone
dynstrip: character 9 "Eve" of account 4294967295 goes: its account is gone
dynstrip: 5 of 9 characters go, and 2 objects with them
END
same 'report' "$tmp/err" "$tmp/want"
is 'no report' "$(./dynstrip -c "$tmp/access.list" "$tmp/in.txt" \
	2>&1 >/dev/null)" ''

# slots slot ...: write a save with a character of account 5 in each slot.
slots() {
	local n=0 slot

	{
		printf '%s\n' 'total 6144' 'block 0'
		for slot; do
			n=$((n + 1))
			printf '%s\n' @=P id=$n "acct=5 $slot" name=Ann
		done
		printf 'end\nend\n'
	} >"$tmp/in.txt"
}

# The first slots win where all else is the same. Without -m, five stay.
slots 5 4 3 2 1 0
is 'five of six' "$(left -c "$tmp/access.list")" '2 3 4 5 6 '
slots 2147483647 -5
is 'one of two' "$(left -c "$tmp/access.list" -m 1)" '2 '

# Ann, 1, stays, and Bob, 2, goes. Bob built the house 10, but Ann has a key,
# and the other way round for 20. The house 10 names Bob as its vendor. Bob
# alone has 30, where the vendor 35 of Ann stands. 40 is a horse of both that
# Bob rides, and 41 is one that he does not. The only key to the house 70 is in
# the pack of 40. 51 and 52 are a ship in a ticket of Bob, and Ann has a key to
# it.
cat >"$tmp/in.txt" <<'END'
total 6144
block 0
@=P
id=1
acct=5 0
name=Ann
loc=3328 2304 0
@=D
id=3
cont=1
wom_var=lis whatIUnlock 2 obj 11 obj 52
@=P
id=2
acct=7 0
name=Bob
loc=3328 2304 0
@=D
id=4
cont=2
wom_var=lis whatIUnlock 3 obj 20 obj 31 obj 60
@=N
id=40
cont=2
wom_var=lis myBoss 2 obj 1 obj 2
@=C
id=43
cont=40
@=D
id=44
cont=43
wom_var=lis whatIUnlock 1 obj 71
@=D
id=50
cont=2
@=D
id=51
cont=50
multislave=51
multicomponent=51
multicomponent=52
@=D
id=52
cont=50
multislave=51
@=N
id=41
loc=3328 2304 0
wom_var=lis myBoss 2 obj 2 obj 1
@=N
id=42
loc=3328 2304 0
wom_var=lis myBoss 1 obj 2
@=D
id=10
loc=3328 2306 0
multislave=10
multicomponent=11
wom_var=obj creatorId 2
wom_var=lis vendors 1 obj 2
@=D
id=11
loc=3328 2307 0
multislave=10
@=D
id=20
loc=3331 2306 0
multislave=20
wom_var=obj creatorId 1
@=D
id=30
loc=3334 2306 0
multislave=30
multicomponent=31
mtypeid=100
wom_var=lis vendors 1 obj 35
@=D
id=31
loc=3334 2307 0
multislave=30
@=D
id=32
loc=3334 2307 0
wom_scr=guildstone 0
@=N
id=35
name=Moe
loc=3334 2307 0
wom_var=obj owner 1
@=D
id=60
loc=3335 2311 0
@=D
id=70
loc=3338 2306 0
multislave=70
multicomponent=71
mtypeid=100
@=D
id=71
loc=3338 2307 0
multislave=70
end

end
END
list 'ann PW 5 0 0'
is 'what two players own' "$(left -c "$tmp/access.list")" \
	'1 3 41 10 11 20 60 '

prints 'wom_var=lis whatIUnlock 2 obj 11 obj 0
wom_var=lis myBoss 2 obj 0 obj 1
wom_var=obj creatorId 0
wom_var=lis vendors 1 obj 0
wom_var=obj creatorId 1' sed -n '/^wom_var/p' \
	<(./dynstrip -c "$tmp/access.list" "$tmp/in.txt")

# What goes with Bob.
./dynstrip -v -c "$tmp/access.list" "$tmp/in.txt" 2>"$tmp/err" >"$tmp/out"
cat >"$tmp/want" <<'END'
dynstrip: character 2 "Bob" of account 7 goes: its account is gone
dynstrip: the house 30 at 3334 2306 goes
dynstrip: its vendor 35 "Moe" goes
dynstrip: its guildstone 32 goes
dynstrip: the house 70 at 3338 2306 goes
dynstrip: 1 of 2 characters go, and 14 objects with them
END
same 'what goes with a player' "$tmp/err" "$tmp/want"

# A remark is the same as an empty line.
for line in '#' '# the accounts of 1999' '# bob: 11:22 7 0 0' '#0123456:x 7' \
	' # bob 0123456:x 7 0 0' '# bob x0123456789:x 7 0 0' '#PW 7 0 0'; do
	list "$line" 'ann PW 5 0 0'
	is "the remark $line" "$(left -c "$tmp/access.list")" \
		'1 3 41 10 11 20 60 '
done

# Bob goes, who built the houses 10, 20, 30 and 40, the ship 50 and the docked
# ship 61. The key 12 to the first lies in it, the key 21 to the second on open
# ground, and the key 45 to 40 in the house 10. Bob has the last key to 30, where
# the last key to the ship lies, and nobody has one to 70, which he built as well.
# The house 80 has no builder and no key. The ticket 60 of the docked ship lies in
# the first house.
cat >"$tmp/in.txt" <<'END'
total 6144
block 0
@=P
id=2
acct=7 0
name=Bob
loc=3328 2304 0
@=D
id=4
cont=2
wom_var=lis whatIUnlock 4 obj 10 obj 20 obj 30 obj 40
@=D
id=10
loc=3328 2306 0
multislave=10
wom_var=obj creatorId 2
@=C
id=11
loc=3328 2306 0
@=D
id=12
cont=11
wom_var=lis whatIUnlock 1 obj 10
@=D
id=45
cont=11
wom_var=lis whatIUnlock 1 obj 40
@=D
id=60
cont=11
@=D
id=61
cont=60
multislave=61
wom_var=obj creatorId 2
@=D
id=20
loc=3330 2306 0
multislave=20
wom_var=obj creatorId 2
@=D
id=21
loc=3330 2308 0
wom_var=lis whatIUnlock 1 obj 20
@=D
id=30
loc=3332 2306 0
multislave=30
mtypeid=100
wom_var=obj creatorId 2
@=D
id=31
loc=3332 2306 0
wom_var=lis whatIUnlock 1 obj 50
@=D
id=40
loc=3334 2306 0
multislave=40
wom_var=obj creatorId 2
end

block 1
@=D
id=50
loc=3328 2314 0
multislave=50
mtypeid=23
wom_var=obj creatorId 2
@=D
id=70
loc=3330 2314 0
multislave=70
mtypeid=141
wom_var=obj creatorId 2
@=D
id=80
loc=3332 2314 0
multislave=80
end

end
END
is 'the last key to a house' "$(left -c "$tmp/access.list")" \
	'10 11 12 45 60 61 20 21 40 80 '
./dynstrip -v -c "$tmp/access.list" "$tmp/in.txt" 2>&1 >"$tmp/out" |
	sed 1d >"$tmp/err"
cat >"$tmp/want" <<'END'
dynstrip: the ship 10 at 3328 2306 stays: a key to it lies somewhere
dynstrip: the ship 20 at 3330 2306 stays: a key to it lies somewhere
dynstrip: the house 30 at 3332 2306 goes
dynstrip: the ship 40 at 3334 2306 stays: a key to it lies somewhere
dynstrip: the ship 50 at 3328 2314 goes
dynstrip: the house 70 at 3330 2314 goes
dynstrip: 1 of 1 characters go, and 5 objects with them
END
same 'the houses that go' "$tmp/err" "$tmp/want"

# Bob goes, and with him the houses 10 and 30. The keys to their neighbours, 20
# and 40, lie in these. The house 20 stands right beside 10, with the locked down
# chest 22 at its wall. A corner of 40, where 42 lies, reaches into the outline of
# 30.
cat >"$tmp/in.txt" <<'END'
total 6144
block 0
@=P
id=2
acct=7 0
name=Bob
loc=3328 2310 0
@=D
id=10
loc=3328 2304 0
mtypeid=100
multislave=10
multicomponent=11
wom_var=obj creatorId 2
@=D
id=11
loc=3329 2304 0
multislave=10
@=D
id=12
loc=3329 2304 0
wom_scr=lockdown
@=D
id=20
loc=3331 2304 0
mtypeid=100
multislave=20
multicomponent=21
@=D
id=21
loc=3330 2304 0
multislave=20
@=C
id=22
loc=3330 2304 0
wom_scr=lockdown
@=D
id=23
cont=22
wom_var=lis whatIUnlock 1 obj 20
@=D
id=30
loc=3333 2306 0
mtypeid=100
multislave=30
multicomponent=31
multicomponent=32
wom_var=obj creatorId 2
@=D
id=31
loc=3334 2306 0
multislave=30
@=D
id=32
loc=3334 2308 0
multislave=30
@=D
id=33
loc=3334 2307 0
@=D
id=40
loc=3332 2308 0
mtypeid=100
multislave=40
multicomponent=41
@=D
id=41
loc=3333 2308 0
multislave=40
@=D
id=42
loc=3333 2308 0
wom_var=lis whatIUnlock 1 obj 40
end

end
END
is 'what lies between two houses' "$(left -c "$tmp/access.list")" \
	'20 21 22 23 40 41 42 '

# The corners 12 and 42 are as near to one of Ann's houses as to one of Bob's. His
# ship 50 lies at her house 60: 52 is on its deck, 63 stands in a corner of the
# house, and 53 on the shore.
cat >"$tmp/in.txt" <<'END'
total 6144
block 0
@=P
id=1
acct=5 0
name=Ann
loc=3335 2310 0
@=P
id=2
acct=7 0
name=Bob
loc=3335 2310 0
@=D
id=10
loc=3328 2305 0
mtypeid=100
multislave=10
multicomponent=11
wom_var=obj creatorId 2
@=D
id=11
loc=3329 2306 0
multislave=10
@=D
id=12
loc=3329 2305 0
wom_scr=lockdown
@=D
id=20
loc=3329 2304 0
mtypeid=100
multislave=20
multicomponent=21
wom_var=obj creatorId 1
@=D
id=21
loc=3330 2305 0
multislave=20
@=D
id=30
loc=3332 2305 0
mtypeid=100
multislave=30
multicomponent=31
wom_var=obj creatorId 1
@=D
id=31
loc=3333 2306 0
multislave=30
@=D
id=40
loc=3333 2304 0
mtypeid=100
multislave=40
multicomponent=41
wom_var=obj creatorId 2
@=D
id=41
loc=3334 2305 0
multislave=40
@=D
id=42
loc=3333 2305 0
@=D
id=50
loc=3330 2308 0
mtypeid=0
multislave=50
multicomponent=51
wom_var=obj creatorId 2
@=D
id=51
loc=3331 2307 0
multislave=50
@=D
id=52
loc=3330 2308 0
@=D
id=53
loc=3330 2307 0
@=D
id=60
loc=3328 2308 0
mtypeid=100
multislave=60
multicomponent=61
multicomponent=62
wom_var=obj creatorId 1
@=D
id=61
loc=3328 2311 0
multislave=60
@=D
id=62
loc=3331 2311 0
multislave=60
@=D
id=63
loc=3331 2308 0
end

end
END
list 'ann PW 5 0 0'
is 'the houses of one neighbor' "$(left -c "$tmp/access.list")" \
	'1 12 20 21 30 31 42 53 60 61 62 63 '
list 'bob PW 7 0 0'
is 'the houses and the ship of the other' "$(left -c "$tmp/access.list")" \
	'2 10 11 12 40 41 42 50 51 52 53 '
list 'cat PW 9 0 0'
is 'what lies between houses that all go' "$(left -c "$tmp/access.list")" '53 '
is 'what lies beside a ship' "$(left -p)" \
	'1 2 10 11 12 20 21 30 31 40 41 42 50 51 52 60 61 62 63 '

# rejects line: a line that is no account ends the run.
rejects() {
	list 'ann PW 5 0 0' "$1"
	fails 1 "dynstrip: $tmp/access.list:2: not an account" \
		./dynstrip -c "$tmp/access.list" "$tmp/in.txt"
}

rejects 'bob 7 0 0'
rejects 'PW 7 0 0'
rejects ' PW 7 0 0'
rejects 'bobPW 7 0 0'
rejects 'bob 11:22 7 0 0'
rejects 'bob 0PW 7 0 0'
rejects 'bob PW0 7 0 0'
rejects "bob ${pw%7} 7 0 0"
rejects "bob ${pw#0} 7 0 0"
rejects "bob ${pw/a/g} 7 0 0"
rejects "bob ${pw%7}g 7 0 0"
rejects 'bob PW'
rejects 'bob PW '
rejects 'bob PW x 0 0'
rejects 'bob PW 7x 0 0'
rejects 'bob PW -7 0 0'
rejects 'bob PW 4294967296 0 0'
rejects 'bob PW 99999999999999999999 0 0'
rejects 'bob PW 7'
rejects 'bob PW 7 0'
rejects 'bob PW 7 0 x'
rejects 'bob PW 7 0 256'
rejects 'bob PW 7 4294967296 0'
rejects 'bob PW 7 0 0cat PW 9 0 0'
rejects 'bob PW 7 0 0 cat PW 9 0 0'
rejects "bob PW 7 0 0 $(printf %032d 0)"
rejects '# bob PW 7 0 0'
rejects ' #bob PW 7 0 0 Bob'
rejects '# bob 01234567:x 7 0 0'

# A file that is cut off, behind a level that looks whole.
for line in "bob $pw 7 0 0" "bob $pw 7 0 0 Bob" 'bob 0123456789abcdef'; do
	printf %s "ann $pw 5 0 0"$'\n'"$line" >"$tmp/access.list"
	fails 1 "dynstrip: $tmp/access.list:2: not an account" \
		./dynstrip -c "$tmp/access.list" "$tmp/in.txt"
done

# The number of another account, and a zero byte in place of a newline.
list 'ann PW 5 0 0' 'bob PW 5 0 0'
fails 1 "dynstrip: $tmp/access.list:2: account 5 is there twice" \
	./dynstrip -c "$tmp/access.list" "$tmp/in.txt"
printf '%s\0%s\n' "ann $pw 5 0 0" "bob $pw 7 0 0" >"$tmp/access.list"
fails 1 "dynstrip: $tmp/access.list:1: a zero byte" \
	./dynstrip -c "$tmp/access.list" "$tmp/in.txt"
list ''
fails 1 "dynstrip: $tmp/access.list: no accounts" \
	./dynstrip -c "$tmp/access.list" "$tmp/in.txt"
fails 1 "dynstrip: cannot open $tmp/none: No such file or directory" \
	./dynstrip -c "$tmp/none" "$tmp/in.txt"
fails 1 "dynstrip: cannot read $tmp: Is a directory" \
	./dynstrip -c "$tmp" "$tmp/in.txt"

fails 1 "dynstrip: cannot open $tmp/none: No such file or directory" \
	./dynstrip -p "$tmp/none"
fails 1 'dynstrip: cannot write standard output: No space left on device' \
	full ./dynstrip -p "$tmp/in.txt"

finish dynstrip
