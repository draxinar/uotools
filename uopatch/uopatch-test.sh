#!/bin/bash
#
# uopatch-test.sh: test uopatch with a server that plays a script.

# The scripts are in quotes, for serve to run.
# shellcheck disable=SC2016,SC2119,SC2120

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=uopatch/cases.sh
. ./cases.sh

# The server has these functions from its environment, and num and str.
export tmp

# list file ...: write a list of files in $tmp/srv.
list() {
	local f

	for f; do
		str "$f"
		num "$(stat -c %s "$tmp/srv/$f")"
	done
	num 0
}

# give file [offset]: write a file in $tmp/srv, in two pieces.
give() {
	local n size

	size=$(stat -c %s "$tmp/srv/$1")
	n=$((size - ${2-0}))
	str "$1"
	num "$size" $((n - 1))
	tail -c "$n" "$tmp/srv/$1" | head -c -1
	num 1
	tail -c 1 "$tmp/srv/$1"
	num 0
}

# rest [file]: read what else the client says, into a file if it is given.
rest() {
	cat >"${1-/dev/null}"
}
export -f num str list give rest

# client option ...: run uopatch on $tmp/disc, beside a server that runs
# $script once, or $count times.
count=1
client() {
	./serve "$count" "$script" ./uopatch -s 127.0.0.2 -p PORT "$@" \
		"$tmp/disc" | sed "s/^127\.0\.0\.2:[0-9]*$/server/"
	return "${PIPESTATUS[0]}"
}

# refuses want script [file]: check that uopatch fails with want when the
# server runs the script, that the client in $tmp/disc stays as it is, and that
# only the file is left of what the server gave.
refuses() {
	local before got status=0

	rm -rf -- "$tmp/disc/patch"
	mkdir "$tmp/disc/patch"
	before=$(files "$tmp/disc")
	script=$2
	got=$(client 2>&1 >/dev/null) || status=$?
	is "$2" "status $status: ${got//:[0-9][0-9][0-9]*:/:PORT:}" \
		"status 1: uopatch: $1"
	is "the patches after $2" "$(ls "$tmp/disc/patch")" "${3-}"
	mv "$tmp/disc/patch" "$tmp/part"
	is "the files after $2" "$(files "$tmp/disc")" "$before"
	mv "$tmp/part" "$tmp/disc/patch"
}

usage='usage: uopatch [-nv] [-p port] [-s host] [-V version] [dir]'
prints "$usage" ./uopatch -h
fails 2 "./uopatch: invalid option -- 'z'"$'\n'"$usage" ./uopatch -z
fails 2 "$usage" ./uopatch dir dir
for port in '' x 1x -1 65536 99999999999999999999; do
	fails 2 "$usage" ./uopatch -p "$port"
done

a=gold_win32_2-0-0
b=gold_win32_2-0-1
patch "srv/$a" 'Win32_UO_Gold 1\n' Client.exe c0 c1 Music/New.mp3 - m1
patch "srv/$b" 'Win32_UO_Gold 2\n' Client.exe c1 c2 art.mul a0 a2
export a b

# A session. The server lists the numbers of the second patch before the
# patch, as some do.
session='num 1 1 1 0; list $a.rtp $a.pat $b.pat $b.rtp
	give $a.rtp; give $a.pat; give $b.rtp; give $b.pat'
disc
script="$session; "'num 0 0; rest "$tmp/said"'
prints "server
get $a.rtp
$tmp/disc/patch/$a.rtp
  Client.exe     [update] applied
  Music/New.mp3  [add   ] applied
get $a.pat
get $b.rtp
$tmp/disc/patch/$b.rtp
  Client.exe     [update] applied
  art.mul        [update] applied
get $b.pat" client -v
is 'the files' "$(files "$tmp/disc")" 'Client.exe=c2
Music/New.mp3=m1
art.mul=a2
login.cfg=l0'
prints $'Win32_UO_Shared 0\r\nWin32_UO_Gold 2\r' cat "$tmp/disc/Verinfo"
is 'the date of a file' "$(dated "$tmp/disc/Client.exe")" \
	'2001-02-03 04:05:06'
{
	num 21 1 && str Win32_UO_Shared && num 0 1 && str Win32_UO_Gold && num 0
	for f in "$a.rtp" "$a.pat" "$b.rtp" "$b.pat"; do
		num 2 && str "$f" && num 0
	done
	num 1 && str Win32_UO_Shared && num 0 1 && str Win32_UO_Gold && num 2 0
} >"$tmp/want"
same 'what the client says' "$tmp/said" "$tmp/want"
script='num 1 1 1 0 0; rest "$tmp/said"'
prints '' client
prints server client -v

# Whatever the order of a list, the numbers of a patch follow the patch.
for order in '$a.pat $b.pat $a.rtp $b.rtp' '$a.rtp $b.rtp $a.pat $b.pat' \
	'$b.pat $a.rtp $b.rtp $a.pat'; do
	disc
	script="num 1 1 1 0; list $order; give \$a.rtp; give \$a.pat
		give \$b.rtp; give \$b.pat; num 0 0; rest"
	prints '' client
	is "the files of the list $order" "$(files "$tmp/disc")" 'Client.exe=c2
Music/New.mp3=m1
art.mul=a2
login.cfg=l0'
done

# With -n it only gets the files. They serve the next time.
disc
script="$session; num 0 0; rest"
prints '' client -n
is 'the files with -n' "$(cd "$tmp/disc" && find . -type f | LC_ALL=C sort)" \
	"./CLIENT.EXE
./Verinfo
./art.mul
./login.cfg
./patch/$a.pat
./patch/$a.rtp
./patch/$b.pat
./patch/$b.rtp"
mv "$tmp/disc/patch" "$tmp/disc/Patch"
cp "$tmp/srv/$a.rtp" "$tmp/disc/Patch/${a^^}.RTP"
rm "$tmp/disc/Patch/$a.rtp"
head -c 100 "$tmp/srv/$b.rtp" >"$tmp/disc/Patch/$b.rtp"
cat "$tmp/srv/$b.rtp" >>"$tmp/disc/Patch/$b.pat"
script='num 1 1 1 0; list $a.rtp $a.pat $b.rtp $b.pat
	give $b.rtp 100; give $b.pat; num 0 0; rest "$tmp/said"'
prints '' client
is 'the files got in two runs' "$(files "$tmp/disc")" 'Client.exe=c2
Music/New.mp3=m1
art.mul=a2
login.cfg=l0'
{
	num 21 1 && str Win32_UO_Shared && num 0 1 && str Win32_UO_Gold && num 0
	num 2 && str "$b.rtp" && num 100 2 && str "$b.pat" && num 0
	num 1 && str Win32_UO_Shared && num 0 1 && str Win32_UO_Gold && num 2 0
} >"$tmp/want"
same 'the requests for the rest' "$tmp/said" "$tmp/want"

# With -V it stops at a version, once it knows that the server has it.
disc
script='num 1 1 1
	for i in 1 2 3; do num 0; list $a.rtp $a.pat $b.rtp $b.pat; done
	give $a.rtp; give $a.pat; rest'
prints '' client -V 2.0.0
prints $'Win32_UO_Shared 0\r\nWin32_UO_Gold 1\r' cat "$tmp/disc/Verinfo"
is 'the files of 2.0.0' "$(files "$tmp/disc")" 'Client.exe=c1
Music/New.mp3=m1
art.mul=a0
login.cfg=l0'
script='num 1 1 1 0; list $b.rtp $b.pat
	num 0; list $a.rtp $a.pat $b.rtp $b.pat; rest "$tmp/said"'
for option in -v -n; do
	prints server client $option -v -V 2.0.0
	is "the client with $option -V a second time" \
		"$(files "$tmp/disc")" 'Client.exe=c1
Music/New.mp3=m1
art.mul=a0
login.cfg=l0'
done
{
	num 21 1 && str Win32_UO_Shared && num 0 1 && str Win32_UO_Gold && num 1
	num 1 && str Win32_UO_Shared && num 0 1 && str Win32_UO_Gold && num 0 0
} >"$tmp/want"
same 'the question for the version before' "$tmp/said" "$tmp/want"
script='num 1 1 1 0; list $b.rtp $b.pat; num 0; list $a.rtp $a.pat $b.rtp $b.pat
	num 0; list $b.rtp $b.pat; give $b.rtp; give $b.pat; num 0 0; rest'
fails 1 'uopatch: 9.9: the server offers no patch that makes this version' \
	client -V 9.9
rm -r "$tmp/disc/patch"
is 'the client after a version that is not there' \
	"$(files "$tmp/disc")" 'Client.exe=c1
Music/New.mp3=m1
art.mul=a0
login.cfg=l0'

# A client that has changed to another component is past the last patch of the
# first one.
verinfo 'Win32_UO_Gold 1\nWin32_AOS2D 1\nWin32_UOSA 0\n'
script='num 1 1 1; for i in 1 2 3; do list $b.rtp $b.pat; num 0 0; done
	give $b.rtp; give $b.pat; num 0 0 0; rest "$tmp/said"'
fails 1 'uopatch: 2.0.0: the server offers no patch that makes this version' \
	client -V 2.0.0
{
	num 21 1 && str Win32_UO_Gold && num 1 1 && str Win32_AOS2D && num 1 1
	str Win32_UOSA && num 0 1 && str Win32_UO_Gold && num 1 1
	str Win32_AOS2D && num 0
} >"$tmp/want"
is 'the question for the version of the last component' \
	"$(cmp -n "$(stat -c %s "$tmp/want")" "$tmp/said" "$tmp/want")" ''

disc
script='num 1 1 1
	for i in 1 2 3; do num 0; list $a.rtp $a.pat $b.rtp $b.pat; done
	give $a.rtp; give $a.pat; rest'
prints '' client -n -V 2.0.0
is 'the files with -n -V' "$(ls "$tmp/disc/patch")" "$a.pat
$a.rtp"
script='num 1 1 1; for i in 1 2 3; do num 0; list $a.rtp $a.pat; done
	num 0 0; rest'
fails 1 'uopatch: 9.9: the server offers no patch that makes this version' \
	client -n -V 9.9

# A server can list files that are no patches.
echo hello >"$tmp/srv/readme.txt"
disc
script='num 1 1 1 0; list $a.rtp $a.pat readme.txt
	give $a.rtp; give $a.pat; give readme.txt; num 0 0; rest'
prints '' client -n
is 'the files with -n of a list with another' "$(ls "$tmp/disc/patch")" \
	"$a.pat
$a.rtp
readme.txt"

# The two files of a patch belong together in any case.
disc
cp "$tmp/srv/$a.pat" "$tmp/srv/${a^}.pat"
script='num 1 1 1 0; list $a.rtp ${a^}.pat; give $a.rtp; give ${a^}.pat; num 0 0
	rest'
prints '' client -n
is 'the files with -n of a patch in two cases' \
	"$(LC_ALL=C ls "$tmp/disc/patch")" "${a^}.pat
$a.rtp"
rm -r "$tmp/disc/patch"
script='num 1 1 1
	for i in 1 2 3; do num 0; list $a.rtp ${a^}.pat; done
	give $a.rtp; give ${a^}.pat; rest'
prints '' client -V 2.0.0
prints $'Win32_UO_Shared 0\r\nWin32_UO_Gold 1\r' cat "$tmp/disc/Verinfo"

# A patch can leave its last steps to the client, in the file patpat.def. The
# client takes them when it finds that, so it comes last. A server gives the
# later patches to a client that has the number from there.
def='moveandreplacefile uopatch.exe uopatch.bin\r
changepatchnumber Win32_UO_Gold 2\r
'
d=gold_win32_4-0-0
e=gold_win32_4-0-1
patch "srv/$d" 'Win32_UO_Gold 1' Client.exe c0 c1 patpat.def - "$def" \
	uopatch.bin - p1
patch "srv/$e" 'Win32_UO_Gold 3' Client.exe c1 c2 patpat.def "$def" -
export d e
starts='num 1 1 1 0; list $d.rtp $d.pat; give $d.rtp; give $d.pat
	num 0; list $e.rtp $e.pat'
left='Client.exe=c2
art.mul=a0
login.cfg=l0
uopatch.exe=p1'
disc
file "$tmp/disc/UOPatch.exe" p0
cp -rp "$tmp/disc" "$tmp/before"
script="$starts; "'give $e.rtp; give $e.pat; num 0 0; rest "$tmp/said"'
prints "server
get $d.rtp
$tmp/disc/patch/$d.rtp
  Client.exe     [update] applied
  uopatch.bin    [add   ] applied
  patpat.def     [add   ] applied
get $d.pat
  uopatch.exe    [update] from uopatch.bin
get $e.rtp
$tmp/disc/patch/$e.rtp
  Client.exe     [update] applied
  patpat.def     [delete] skip (already current)
get $e.pat" client -v
is 'the files after a start' "$(files "$tmp/disc")" "$left"
prints $'Win32_UO_Shared 0\r\nWin32_UO_Gold 3\r' cat "$tmp/disc/Verinfo"
{
	num 21 1 && str Win32_UO_Shared && num 0 1 && str Win32_UO_Gold && num 0
	num 2 && str "$d.rtp" && num 0 2 && str "$d.pat" && num 0
	num 1 && str Win32_UO_Shared && num 0 1 && str Win32_UO_Gold && num 2
	num 2 && str "$e.rtp" && num 0 2 && str "$e.pat" && num 0
	num 1 && str Win32_UO_Shared && num 0 1 && str Win32_UO_Gold && num 3 0
} >"$tmp/want"
same 'what the client says after a start' "$tmp/said" "$tmp/want"

# So -V and -n look at the patches before.
rm -r "$tmp/disc"
cp -rp "$tmp/before" "$tmp/disc"
script='num 1 1 1; for i in 1 2 3; do num 0; list $d.rtp $d.pat; done
	give $d.rtp; give $d.pat; num 0; list $e.rtp $e.pat
	num 0; list $d.rtp $d.pat; num 0; list $e.rtp $e.pat
	give $e.rtp; give $e.pat; rest'
prints '' client -V 4.0.1
is 'the files of 4.0.1' "$(files "$tmp/disc")" "$left"

# The client has 4.0.0 with the number from there, too, but not if the server
# knows none before.
disc
verinfo 'Win32_UO_Gold 2'
script='num 1 1 1; list $e.rtp $e.pat; num 0; list $d.rtp $d.pat; rest'
prints '' client -V 4.0.0
script='num 1 1 1 0 0 0; rest'
fails 1 'uopatch: 4.0.0: the server offers no patch that makes this version' \
	client -V 4.0.0
rm -r "$tmp/disc"
cp -rp "$tmp/before" "$tmp/disc"
script="$starts; "'give $e.rtp; give $e.pat; num 0 0; rest'
prints '' client -n
is 'the files with -n of two lists' "$(ls "$tmp/disc/patch")" "$d.pat
$d.rtp
$e.pat
$e.rtp"
rm -r "$tmp/disc/patch"
same 'the client after -n' "$tmp/disc" "$tmp/before"

# left text numbers files: run the client with a patpat.def file that a patch
# left there, and check the numbers and the files after it.
left() {
	disc
	file "$tmp/disc/uopatch.exe" p0
	file "$tmp/disc/uopatch.bin" p1
	file "$tmp/disc/PatPat.def" "$1"
	script='num 1 1 1 0 0; rest'
	prints '' client
	is "the numbers after $1" "$(tr -d '\r' <"$tmp/disc/Verinfo")" "$2"
	is "the files after $1" "$(files "$tmp/disc" | grep '=p')" "$3"
}
numbers='Win32_UO_Shared 0
Win32_UO_Gold 0'
left '' "$numbers" $'uopatch.bin=p1\nuopatch.exe=p0'
left 'MoveAndReplaceFile UoPatch.exe uopatch.BIN' "$numbers" UoPatch.exe=p1
left 'moveandreplacefile new.exe uopatch.bin' "$numbers" \
	$'new.exe=p1\nuopatch.exe=p0'
left 'moveandreplacefile uopatch.exe uo.bin' "$numbers" \
	$'uopatch.bin=p1\nuopatch.exe=p0'
left '\n\nmove uopatch.exe uopatch.bin\nmoveandreplacefile uopatch.exe' \
	"$numbers" $'uopatch.bin=p1\nuopatch.exe=p0'
left 'changepatchnumber Win32_UO_Gold 7\nchangepatchnumber Win32_ML 31' \
	'Win32_UO_Shared 0
Win32_UO_Gold 7' $'uopatch.bin=p1\nuopatch.exe=p0'
for number in 7x -1 2147483648; do
	left "changepatchnumber Win32_UO_Gold $number" "$numbers" \
		$'uopatch.bin=p1\nuopatch.exe=p0'
done
for name in '../x uopatch.bin' 'uopatch.exe a/b' 'uopatch.exe a\\b'; do
	file "$tmp/disc/patpat.def" "moveandreplacefile $name"
	fails 1 "uopatch: $tmp/disc/patpat.def: it has a bad file name" \
		./uopatch -s 127.0.0.1 -p 1 "$tmp/disc"
done
before=$(tree "$tmp/disc")
script='num 1 1 1 0 0; rest'
prints '' client -n
is 'the client with -n' "$(tree "$tmp/disc")" "$before"

# With -n it counts from the numbers that patpat.def will give, too.
file "$tmp/disc/patpat.def" 'changepatchnumber Win32_UO_Gold 7'
script='num 1 1 1 0 0; rest "$tmp/said"'
prints '' client -n
{
	num 21 1 && str Win32_UO_Shared && num 0 1 && str Win32_UO_Gold && num 7
	num 0
} >"$tmp/want"
same 'what the client says with -n and patpat.def' "$tmp/said" "$tmp/want"
ln -sf patpat.def "$tmp/disc/patpat.def"
want="uopatch: $tmp/disc/patpat.def: Too many levels of symbolic links"
fails 1 "$want" ./uopatch -s 127.0.0.1 -p 1 "$tmp/disc"
script='num 1 1 1 0 0; rest'
fails 1 "$want" client -n

# The server can have something to say, or name another one.
disc
script='num 1 1 2; str "$(printf "Hi\033[2J\r\n\tyou\177")"; num 0 0
	rest'
prints $'Hi[2J\n\tyou' client
script='num 1 1 2 10; printf "\303\234\302\2332J\n\302\240\237"; num 0 0; rest'
prints $'\u00dc\302?2J\n\u00a0\237' client
script='if [ "$CONN" = 1 ]; then num 1 0 $((127 << 24 | 2)) "$PORT"
	else num 1 1 1 0 0; fi; rest'
count=2
prints $'server\nserver' client -v
script='num 1 0 $((127 << 24 | 2)) "$PORT"; rest'
count=9
got=$(client 2>&1)
is 'servers that name each other' "$?: ${got//:[0-9][0-9]*:/:PORT:}" \
	'1: uopatch: 127.0.0.2:PORT: too many servers in a row'
count=1

# A server that fails.
disc
closed='127.0.0.2:PORT: the connection was closed'
refuses "$closed" 'true'
refuses "$closed" 'num 1 1 1; head -c 4 >/dev/null'
refuses "$closed" 'num 1 1 1 0; str a; head -c 56 >/dev/null'
refuses '127.0.0.2:PORT: protocol 2 instead of 1' 'num 2 1 1; rest'
refuses '127.0.0.2:PORT: the server reports an error' \
	'num 1 1 0; rest'
refuses '127.0.0.2:PORT: the server gives no patches' \
	'num 1 1 3; str closed; rest'
is 'the text of a closed server' "$(client 2>/dev/null)" closed
refuses '127.0.0.2:PORT: status 4 is unknown' 'num 1 1 4; rest'
for name in ../a.pat a/b.pat 'a\b.pat' .a; do
	export name
	refuses '127.0.0.2:PORT: a file in the list has a bad name' \
		'num 1 1 1; str "$name"; num 1 0 0; rest'
done
refuses '127.0.0.2:PORT: a name has a control character' \
	'num 1 1 1; str "$(printf "a\033.pat")"; num 1 0 0; rest'
refuses '127.0.0.2:PORT: a name has a control character' \
	'num 1 1 1 7; printf "a\302\233.pat"; num 1 0 0; rest'
refuses '127.0.0.2:PORT: a name has 256 bytes' \
	'num 1 1 1 256; rest'
refuses "$tmp/disc/patch/$a.rtp: the server does not give it" \
	'num 1 1 1 0; list $a.rtp; num 0; rest'
refuses "$tmp/disc/patch/$a.rtp: the server gives too little" \
	'num 1 1 1 0; list $a.rtp; str $a.rtp; num 9 2; printf ab; num 0
	rest'
head -c 9 "$tmp/srv/$a.rtp" >"$tmp/disc/patch/$a.rtp"
script='num 1 1 1 0; list $a.rtp; give $a.rtp; rest'
fails 1 "uopatch: $tmp/disc/patch/$a.rtp: the server gives too much" client
is 'a file that is too long' "$(ls "$tmp/disc/patch")" ''
again='uopatch: 127.0.0.2:PORT: the server gives the same patches again'
old='num 0; list $a.rtp $a.pat; give $a.rtp; give $a.pat'
other='num 0; list readme.txt; give readme.txt'
for script in "num 1 1 1; $old; $old; rest" \
	"num 1 1 1; $other; num 0 0; rest"; do
	for option in -v -n; do
		disc
		got=$(client $option 2>&1 >/dev/null)
		is "a server that has nothing new with $option" \
			"$?: ${got//:[0-9][0-9]*:/:PORT:}" "1: $again"
	done
done
patch srv/back 'Win32_UO_Gold 1' Client.exe c0 c1 \
	patpat.def - 'changepatchnumber Win32_UO_Gold 0'
disc
script='num 1 1 1
	for i in 1 2 3; do
		num 0; list back.rtp back.pat; give back.rtp; give back.pat
	done; rest'
got=$(client 2>&1)
is 'a patch that takes the number back' "$?: ${got//:[0-9][0-9]*:/:PORT:}" \
	"1: $again"
disc
refuses '127.0.0.2:PORT: the list is too long' \
	'num 1 1 1; while str a.pat && num 1; do :; done; rest'

# After a lost connection, it goes on with the part that it has.
head -c 30000 /dev/zero | tr '\0' x >"$tmp/big"
./mkrtp big.mul - "$tmp/big" >"$tmp/srv/big.rtp"
echo Win32_UO_Gold 1 >"$tmp/srv/big.pat"
disc
refuses "$closed" 'num 1 1 1 0; list big.rtp big.pat
	give big.rtp | head -c 20000; head -c 75 >/dev/null' big.rtp
part=$(stat -c %s "$tmp/disc/patch/big.rtp")
is "a part of $part bytes" "$((part > 9999 && part < 20000))" 1
export part
script='num 1 1 1 0; list big.rtp big.pat; give big.rtp $part; give big.pat
	num 0 0; rest'
prints '' client
same 'a file in two parts' "$tmp/disc/big.mul" "$tmp/big"

# It goes on after a stop, as by ^Z and fg, while it waits for the server.
disc
script='num 1 1 1 0; sleep 0.2; read -r client <"$tmp/client"
	kill -STOP "$client"; sleep 0.2; kill -CONT "$client"
	list $a.rtp $a.pat; give $a.rtp; give $a.pat; num 0 0; rest'
prints '' ./serve 1 "$script" bash -c 'echo $$ >"$tmp/client"
	exec ./uopatch -s 127.0.0.2 -p "$PORT" "$tmp/disc"'
prints $'Win32_UO_Shared 0\r\nWin32_UO_Gold 1\r' cat "$tmp/disc/Verinfo"

# A patch stops at a file that does not fit. The ones before it count.
disc
file "$tmp/disc/art.mul" x
script="$session; rest"
fails 1 "uopatch: $tmp/disc/art.mul: the file is another version" client
prints $'Win32_UO_Shared 0\r\nWin32_UO_Gold 1\r' cat "$tmp/disc/Verinfo"
disc
rm "$tmp/disc/art.mul"
fails 1 "uopatch: $tmp/disc/art.mul: the file is missing" client
prints $'Win32_UO_Shared 0\r\nWin32_UO_Gold 1\r' cat "$tmp/disc/Verinfo"

# A damaged patch goes, and the next run gets it again.
patch srv/cut 'Win32_UO_Gold 1' Client.exe c0 c1
patch srv/bad 'Win32_UO_Gold 1' Client.exe c0 c1
data=$(LC_ALL=C grep -abo $'\xb5\x9c' "$tmp/srv/bad.rtp" | cut -d: -f1)
printf x | dd of="$tmp/srv/bad.rtp" bs=1 seek=$((data + 20)) \
	conv=notrunc 2>/dev/null
head -c 99 "$tmp/srv/bad.rtp" >"$tmp/srv/cut.rtp"
disc
refuses "$tmp/disc/patch/cut.rtp: damaged or cut short" \
	'num 1 1 1 0; list cut.rtp; give cut.rtp; rest'
refuses "$tmp/disc/patch/bad.rtp: damaged data" \
	'num 1 1 1 0; list bad.rtp; give bad.rtp; rest'
echo x y z >"$tmp/srv/x.pat"
refuses "$tmp/disc/patch/x.pat: a line is not a name and a number" \
	'num 1 1 1 0; list x.pat; give x.pat; rest'
script='num 1 1 1 0; list cut.rtp cut.pat; give cut.rtp; give cut.pat; rest'
fails 1 "uopatch: $tmp/disc/patch/cut.rtp: damaged or cut short" client -n
is 'the files with -n of a damaged patch' "$(ls "$tmp/disc/patch")" cut.pat

# The server is that of the client's settings, or of the options.
for name in vercfg VerCfg.cfg; do
	disc
	export name
	script='num 1 1 1 0 0; rest'
	prints '' ./serve 1 "$script" bash -c '
		printf "0\r\n.\r\npatch\\\\\r\n%s\r\n%s" "127.0.0.2 $PORT" \
			"0 40% 80%" >"$tmp/disc/$name"
		./uopatch "$tmp/disc"'
	prints '' ./serve 1 "$script" bash -c '
		printf "0 . patch 127.0.0.2 1\n" >"$tmp/disc/$name"
		./uopatch -p $PORT "$tmp/disc"'
	prints '' ./serve 1 "$script" bash -c '
		printf "0 . patch 0.0.0.x $PORT\n" >"$tmp/disc/$name"
		./uopatch -s 127.0.0.2 "$tmp/disc"'
done

# A client that has both files from 4.0.0p on takes the new one.
echo '0 . patch 0.0.0.x 1' >"$tmp/disc/vercfg"
prints '' ./serve 1 "$script" bash -c '
	printf "0 . patch 127.0.0.2 $PORT\n" >"$tmp/disc/$name"
	./uopatch "$tmp/disc"'
fails 1 "uopatch: $tmp/disc: another program is patching it" \
	flock "$tmp/disc" ./uopatch -s 127.0.0.1 -p 1 "$tmp/disc"
fails 1 'uopatch: 127.0.0.1:1: Connection refused' \
	./uopatch -s 127.0.0.1 -p 1 "$tmp/disc"
for text in '' '0 . patch' '0 . patch localhost' '0 . patch localhost x'; do
	echo "$text" >"$tmp/disc/VerCfg.cfg"
	fails 1 "uopatch: $tmp/disc/VerCfg.cfg: it has no server" \
		./uopatch "$tmp/disc"
done
script='num 1 1 1 0 0; rest'
prints '' client
rm "$tmp/disc/vercfg" "$tmp/disc/VerCfg.cfg"
ln -s vercfg "$tmp/disc/vercfg"
fails 1 "uopatch: $tmp/disc/vercfg: Too many levels of symbolic links" \
	./uopatch "$tmp/disc"
rm "$tmp/disc/vercfg"
# with five files at most, it leaves a program on port 8888 alone
got=$(exec 3<&- && ulimit -n 5 && ./uopatch "$tmp/disc" 2>&1)
is 'the default server' "$? ${got%: *}" '1 uopatch: localhost:8888'
verinfo 'Win32_UO_Gold'
fails 1 "uopatch: $tmp/disc/Verinfo: a line is not a name and a number" \
	./uopatch "$tmp/disc"
rm "$tmp/disc/Verinfo"
fails 1 "uopatch: $tmp/disc/verinfo: No such file or directory" \
	./uopatch "$tmp/disc"
mkdir "$tmp/disc/verinfo"
fails 1 "uopatch: $tmp/disc/verinfo: Is a directory" ./uopatch "$tmp/disc"

# Files that cannot be written.
disc
script='num 1 1 1 0; list $a.rtp; give $a.rtp; rest'
fails 1 "uopatch: $tmp/disc/patch/$a.rtp: File too large" limited 0 client
rm -r "$tmp/disc/patch"
file "$tmp/disc/patch" ''
fails 1 "uopatch: $tmp/disc/patch/$a.rtp: Not a directory" client
rm "$tmp/disc/patch"
disc
script='num 1 1 1 0; list $a.rtp $a.pat; give $a.rtp; give $a.pat; num 0 0
	rest'
prints '' client
verinfo 'Win32_UO_Gold 0'
cp "$tmp/srv/$a".* "$tmp/disc/patch"
script='num 1 1 1; list $a.rtp $a.pat; rest'
fails 1 "uopatch: $tmp/disc/Verinfo: File too large" limited 0 client
script='num 1 1 1 0 0; rest'
fails 1 'uopatch: standard output: No space left on device' \
	full ./serve 1 "$script" ./uopatch -s 127.0.0.2 -p PORT -v "$tmp/disc"

finish uopatch
