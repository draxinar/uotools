#!/bin/bash
#
# uopatchsrv-test.sh: test uopatchsrv.

# The requests and the answers are in quotes, for eval.
# shellcheck disable=SC2016,SC2034

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=uopatch/cases.sh
. ./cases.sh

# server option ...: run uopatchsrv on a free port, which becomes $port, in
# place of the one before. It starts with SIGCHLD ignored, which it must undo.
pid=
server() {
	stop
	: >"$tmp/log"
	(trap '' CHLD && exec ./uopatchsrv -v -p 0 "$@") 2>>"$tmp/log" &
	pid=$!
	port=
	while [ -z "$port" ] && kill -0 "$pid"; do
		sleep 0.01
		port=$(sed -n 's/^uopatchsrv: port //p' "$tmp/log")
	done
}

# stop: end the server.
stop() {
	[ -z "$pid" ] || { kill "$pid" && wait "$pid"; } 2>/dev/null
	pid=
}

# answers name request want: check that the server gives what the commands in
# want write, after it has read what those in request do.
answers() {
	exec 3<>"/dev/tcp/127.0.0.1/$port"
	eval "$2" >&3
	timeout 20 cat <&3 >"$tmp/got"
	exec 3>&-
	eval "$3" >"$tmp/want"
	same "$1" "$tmp/got" "$tmp/want"
}

# names tree/file ...: write files as in a list.
names() {
	local f

	for f; do
		str "${f##*/}"
		num "$(stat -c %s "$tmp/$f")"
	done
}

usage='usage: uopatchsrv [-v] [-m text] [-p port] tree ...
       uopatchsrv [-v] [-p port] -D text
       uopatchsrv [-v] [-p port] -r host:port'
prints "$usage" ./uopatchsrv -h
fails 2 "./uopatchsrv: invalid option -- 'z'"$'\n'"$usage" ./uopatchsrv -z
fails 2 "$usage" ./uopatchsrv
fails 2 "$usage" ./uopatchsrv -m text
fails 2 "$usage" ./uopatchsrv -m text -D text
fails 2 "$usage" ./uopatchsrv -D text dir
fails 2 "$usage" ./uopatchsrv -r 127.0.0.1:1 dir
fails 2 "$usage" ./uopatchsrv -D text -r 127.0.0.1:1
fails 2 "$usage" ./uopatchsrv -p x dir
for to in 127.0.0.1 127.0.0.1: 127.0.0.1:x 127.0.0.1:65536; do
	fails 2 "$usage" ./uopatchsrv -r "$to"
done

# Two trees. 2.0.0f comes before 2.0.0e1, and one patch has the numbers of two
# components.
patch gold/gold_win32_2-0-0 'Win32_UO_Gold 1' Client.exe c0 c1
patch gold/gold_win32_2-0-0e1 'Win32_UO_Gold 3' Client.exe c3 c1
patch gold/gold_win32_2-0-0f 'Win32_UO_Gold 2' Client.exe c1 c3
patch sa/uosa_win32_3-0-0 'Win32_AOS2D 1\nWin32_UOSA 0' Client.exe c1 c8
patch sa/uosa_win32_4-0-0 'Win32_UOSA 1' Client.exe c8 c9
g1=gold/gold_win32_2-0-0
g2=gold/gold_win32_2-0-0f
g3=gold/gold_win32_2-0-0e1
s1=sa/uosa_win32_4-0-0

server "$tmp/gold" "$tmp/sa"
answers 'a client that ends' 'num 21 0' 'num 1 1 1'
answers 'all patches of a component' 'num 21 1; str Win32_UO_Gold; num 0 0' '
	num 1 1 1; names $g1.rtp $g1.pat $g2.rtp $g2.pat $g3.rtp $g3.pat; num 0'
answers 'those after a number' 'num 21 1; str Win32_UO_Gold; num 2 0' \
	'num 1 1 1; names $g3.rtp $g3.pat; num 0'
answers 'several components' 'num 21
	num 1; str Win32_UO_Shared; num 0
	num 1; str Win32_UOSA; num 0
	num 1; str Win32_UO_Gold; num 3
	num 1; str Win32_UO_Gold; num 4294967295
	num 1; str ""; num 0 0' \
	'num 1 1 1 0; names $s1.rtp $s1.pat; num 0 0 0 0'
size=$(stat -c %s "$tmp/$g1.rtp")
answers 'a file' 'num 21 2; str "${g1##*/}.rtp"; num 0 0' '
	num 1 1 1; names $g1.rtp; num "$size"; cat "$tmp/$g1.rtp"; num 0'
answers 'the rest of a file' 'num 21 2; str "${g1##*/}.rtp"; num 9 0' '
	num 1 1 1; names $g1.rtp; num $((size - 9))
	tail -c +10 "$tmp/$g1.rtp"; num 0'
for n in "$size" 4294967295; do
	answers "a file from $n on" \
		'num 21 2; str "${g1##*/}.rtp"; num "$n" 0' \
		'num 1 1 1; names $g1.rtp; num 0'
done
file "$tmp/gold/secret" x
for name in secret ../gold/secret "$tmp/$g1.rtp" "${g1##*/}" ''; do
	answers "no file $name" 'num 21 2; str "$name"; num 0 0' 'num 1 1 1 0'
done
answers 'a client that is busy' 'num 21 3 3 2; str x; num 0 3 0' 'num 1 1 1 0'

# What the clients ask for goes to standard error.
is 'the log' "$(sed 1d "$tmp/log" | LC_ALL=C sort -u)" \
	"uopatchsrv: 127.0.0.1: after  0
uopatchsrv: 127.0.0.1: after Win32_UOSA 0
uopatchsrv: 127.0.0.1: after Win32_UO_Gold 0
uopatchsrv: 127.0.0.1: after Win32_UO_Gold 2
uopatchsrv: 127.0.0.1: after Win32_UO_Gold 3
uopatchsrv: 127.0.0.1: after Win32_UO_Gold 4294967295
uopatchsrv: 127.0.0.1: after Win32_UO_Shared 0
uopatchsrv: 127.0.0.1: get  0
uopatchsrv: 127.0.0.1: get ../gold/secret 0
uopatchsrv: 127.0.0.1: get $tmp/$g1.rtp 0
uopatchsrv: 127.0.0.1: get ${g1##*/} 0
uopatchsrv: 127.0.0.1: get ${g1##*/}.rtp 0
uopatchsrv: 127.0.0.1: get ${g1##*/}.rtp $size
uopatchsrv: 127.0.0.1: get ${g1##*/}.rtp 4294967295
uopatchsrv: 127.0.0.1: get ${g1##*/}.rtp 9
uopatchsrv: 127.0.0.1: get secret 0
uopatchsrv: 127.0.0.1: get x 0"

# complains want request: check the message about a client's mistake.
complains() {
	: >"$tmp/log"
	exec 3<>"/dev/tcp/127.0.0.1/$port"
	eval "$2" >&3
	timeout 20 cat <&3 >/dev/null
	exec 3>&-
	is "$2" "$(tail -n 1 "$tmp/log")" "uopatchsrv: $1"
}
complains '127.0.0.1: this is no client' 'num 22'
complains '127.0.0.1: request 4 is unknown' 'num 21 4'
complains '127.0.0.1: a name has 256 bytes' 'num 21 1 256'
complains '127.0.0.1: a name has a control character' \
	'num 21 1; str $'\''\033c'\'
complains '127.0.0.1: a name has a control character' \
	'num 21 1 4; printf "a\302\2332"'

# uopatch gets its patches here.
disc
prints '' ./uopatch -s 127.0.0.1 -p "$port" -V 2.0.0f "$tmp/disc"
is 'the files of 2.0.0f' "$(files "$tmp/disc")" 'Client.exe=c3
art.mul=a0
login.cfg=l0'
prints '' ./uopatch -s localhost -p "$port" "$tmp/disc"
prints $'Win32_UO_Shared 0\r\nWin32_UO_Gold 3\r' cat "$tmp/disc/Verinfo"

# Each line of the log is whole, whatever other clients do.
: >"$tmp/log"
{ num 21; for i in {1..200}; do num 2 && str nothing && num 0; done; num 0; } \
	>"$tmp/requests"
clients=()
for i in 1 2 3 4 5 6 7 8; do
	(exec 3<>"/dev/tcp/127.0.0.1/$port" && cat "$tmp/requests" >&3 &&
		timeout 20 cat <&3 >/dev/null) &
	clients+=($!)
done
wait "${clients[@]}"
is 'the lines of eight clients' "$(sort "$tmp/log" | uniq -c)" \
	'   1600 uopatchsrv: 127.0.0.1: get nothing 0'

# A list ends at a patch after which the client must start. That one gives it
# the number 2. The number 4 is just missing.
patch ml/uoml_win32_5-0-0 'Win32_UO_Gold 1' Client.exe c0 c1 \
	patpat.def - 'changepatchnumber Win32_UO_Gold 2'
patch ml/uoml_win32_5-0-1 'Win32_UO_Gold 3' Client.exe c1 c3
patch ml/uoml_win32_5-0-2 'Win32_UO_Gold 5' Client.exe c3 c5
m1=ml/uoml_win32_5-0-0
m2=ml/uoml_win32_5-0-1
m3=ml/uoml_win32_5-0-2
server "$tmp/ml"
answers 'the patches up to a start' 'num 21 1; str Win32_UO_Gold; num 0 0' \
	'num 1 1 1; names $m1.rtp $m1.pat; num 0'
answers 'a client that must start' 'num 21 1; str Win32_UO_Gold; num 1 0' \
	'num 1 1 1 0'
answers 'the patches after a start' 'num 21 1; str Win32_UO_Gold; num 2 0' \
	'num 1 1 1; names $m2.rtp $m2.pat $m3.rtp $m3.pat; num 0'
disc
prints '' ./uopatch -s 127.0.0.1 -p "$port" -V 5.0.1 "$tmp/disc"
prints $'Win32_UO_Shared 0\r\nWin32_UO_Gold 3\r' cat "$tmp/disc/Verinfo"
prints '' ./uopatch -s 127.0.0.1 -p "$port" "$tmp/disc"
is 'the files after a start' "$(files "$tmp/disc")" 'Client.exe=c5
art.mul=a0
login.cfg=l0'

# It goes on where the number has a patch, or where it is not a higher one.
patch more/a 'More 1' a a0 a1 patpat.def - 'changepatchnumber More 2'
patch more/b 'More 2' a a1 a2 patpat.def - 'changepatchnumber More 1'
patch more/c 'More 4' a a2 a4
server "$tmp/more"
answers 'the patches without a start' 'num 21 1; str More; num 0 0' \
	'num 1 1 1; names more/{a,b,c}.{rtp,pat}; num 0'

# So it does behind a damaged patch, which the client finds.
head -c 99 "$tmp/more/b.rtp" >"$tmp/b.rtp"
mv "$tmp/b.rtp" "$tmp/more"
answers 'the patches behind a damaged one' 'num 21 1; str More; num 0 0' \
	'num 1 1 1; names more/{a,b,c}.{rtp,pat}; num 0'

# The files can change while the server runs. It gives what is there.
cp -r "$tmp/ml" "$tmp/gone"
server "$tmp/gone"
rm "$tmp/gone/${m2##*/}.rtp"
answers 'a file that has gone' 'num 21 2; str "${m2##*/}.rtp"; num 0 0' \
	'num 1 1 1 0'
is 'the message about it' "$(tail -n 1 "$tmp/log")" \
	"uopatchsrv: $tmp/gone/${m2##*/}.rtp: No such file or directory"
answers 'the patch after one that has gone' \
	'num 21 1; str Win32_UO_Gold; num 3 0' \
	'num 1 1 1; names $m3.rtp $m3.pat; num 0'
rm "$tmp/gone/${m3##*/}.pat"
answers 'a patch without its number' 'num 21 1; str Win32_UO_Gold; num 3 0' \
	'num 1 1 1 0'
rm "$tmp/gone/${m3##*/}.rtp"
mkdir "$tmp/gone/${m3##*/}.rtp"
complains "$tmp/gone/${m3##*/}.rtp: Is a directory" \
	'num 21 2; str "${m3##*/}.rtp"; num 0 0'

# A client that does not read, or that left, is no trouble for the others.
head -c 9999999 /dev/zero >"$tmp/zero"
./mkrtp zero - "$tmp/zero" >"$tmp/sa/zero.rtp"
echo Win32_Zero 1 >"$tmp/sa/zero.pat"
server "$tmp/gold" "$tmp/sa"
for i in 1 2 3 4 5 6 7 8; do
	disc
	mv "$tmp/disc" "$tmp/disc$i"
done
exec 3<>"/dev/tcp/127.0.0.1/$port"
{ num 21 2 && str zero.rtp && num 0; } >&3
clients=()
for i in 1 2 3 4 5 6 7 8; do
	./uopatch -s 127.0.0.1 -p "$port" "$tmp/disc$i" &
	clients+=($!)
done
wait "${clients[@]}"
exec 3>&-
is 'eight clients at once' "$(cat "$tmp"/disc[1-8]/Client.exe)" \
	c1c1c1c1c1c1c1c1
answers 'the client after those' 'num 21 0' 'num 1 1 1'
: >"$tmp/log"
exec 3<>"/dev/tcp/127.0.0.1/$port"
{ num 21 2 && str zero.rtp && num 0; } >&3
exec 3>&-
for ((i = 0; i < 2000; i++)); do
	grep -q closed "$tmp/log" && break
	sleep 0.01
done
is 'the message about a client that left' "$(tail -n 1 "$tmp/log")" \
	'uopatchsrv: 127.0.0.1: the connection was closed'

# It goes on after a stop, as by ^Z and fg, in the middle of a file too. The
# first stop can find a part of a write done, and a later one none.
zero() {
	exec 3<>"/dev/tcp/127.0.0.1/$port"
	{ num 21 2 && str zero.rtp && num 0 0; } >&3
	for ((i = 0; i < $1; i++)); do
		sleep 0.1
		kill -STOP -- "-$pid"
		sleep 0.1
		kill -CONT -- "-$pid"
	done
	timeout 20 cat <&3
	exec 3>&-
}
set -m
server "$tmp/sa"
set +m
zero 0 >"$tmp/whole"
zero 3 >"$tmp/got"
same 'a file after three stops' "$tmp/got" "$tmp/whole"

# A list ends before a patch that is missing.
rm "$tmp/$g2.rtp"
server "$tmp/gold"
is 'the message about a missing patch' "$(head -n 1 "$tmp/log")" \
	"uopatchsrv: $tmp/$g2.rtp: No such file or directory"
answers 'the patches before a missing one' \
	'num 21 1; str Win32_UO_Gold; num 0 0' \
	'num 1 1 1; names $g1.rtp $g1.pat; num 0'

# The original client cannot take more than 511 files in a round.
for ((i = 1; i <= 300; i++)); do
	cp "$tmp/$g1.rtp" "$tmp/many-$i.rtp"
	echo "Many $i" >"$tmp/many-$i.pat"
done
mkdir "$tmp/many"
mv "$tmp"/many-* "$tmp/many"
patch many/other 'Other 1' Client.exe c1 c3
server "$tmp/many"
# round n: count the names in a list after n and in one of the other component
round() {
	exec 3<>"/dev/tcp/127.0.0.1/$port"
	{ num 21 1 && str Many && num "$1" 1 && str Other && num 0 0; } >&3
	timeout 20 cat <&3 | tr -c '[:alnum:]-' '\n' | grep -cE "$2"
	exec 3>&-
}
is 'the files of a full round' "$(round 0 '^many-') $(round 0 '^other$')" \
	'510 0'
is 'the files of the next one' "$(round 255 '^many-') $(round 255 '^other$')" \
	'90 2'
exec 3<>"/dev/tcp/127.0.0.1/$port"
{ num 21 1 && str Many && num 255 1 && str Many && num 0 0; } >&3
is 'the files of two rounds' \
	"$(timeout 20 cat <&3 | tr -c '[:alnum:]-' '\n' | grep -c '^many-')" 600
exec 3>&-

# What the server says at the start.
server -m 'Hi there' "$tmp/gold"
answers 'a message' 'num 21 0' 'num 1 1 2; str "Hi there"'
server -D 'Closed'
answers 'a server that is closed' 'num 21' 'num 1 1 3; str Closed'
server -r 1.2.3.255:4567
answers 'another server' 'num 21' \
	'num 1 0 $((1 << 24 | 2 << 16 | 3 << 8 | 255)) 4567'

# It takes 128 clients at a time.
fds=()
for ((i = 0; i < 128; i++)); do
	exec {fd}<>"/dev/tcp/127.0.0.1/$port"
	fds+=("$fd")
done
exec 3<>"/dev/tcp/127.0.0.1/$port"
num 21 >&3
is 'what the next client gets' "$(timeout 1 cat <&3 | wc -c)" 0
eval "exec ${fds[0]}>&-"
is 'what it gets once one has left' "$(timeout 20 cat <&3 | wc -c)" 16
exec 3>&-
for fd in "${fds[@]:2}"; do
	eval "exec $fd>&-"
done

# Without -v it has nothing to say. It takes the port of the one before, even if
# that still has a client.
stop
./uopatchsrv -p "$port" "$tmp/gold" 2>"$tmp/quiet" &
pid=$!
until (exec 3<>"/dev/tcp/127.0.0.1/$port" && num 21 0 >&3 &&
	timeout 20 cat <&3) >/dev/null 2>&1; do
	kill -0 "$pid" || break
	sleep 0.01
done
eval "exec ${fds[1]}>&-"
answers 'a server without -v' 'num 21 1; str Win32_UO_Gold; num 0 0' \
	'num 1 1 1; names $g1.rtp $g1.pat; num 0'
is 'the log without -v' "$(cat "$tmp/quiet")" \
	"uopatchsrv: $tmp/$g2.rtp: No such file or directory"

# A server that cannot take a client goes on.
(ulimit -n 4 && exec ./uopatchsrv -p 0 -D Closed) 2>"$tmp/err" &
short=$!
while [ ! -s "$tmp/err" ] && kill -0 "$short"; do sleep 0.01; done
kill "$short"
wait "$short" 2>/dev/null
is 'a server that cannot take a client' "$? $(head -n 1 "$tmp/err")" \
	'143 uopatchsrv: accept: Too many open files'

# Mistakes at the start.
./uopatchsrv -v -D Closed 2>"$tmp/port" &
default=$!
while [ ! -s "$tmp/port" ] && kill -0 "$default"; do sleep 0.01; done
{ kill "$default" && wait "$default"; } 2>/dev/null
is 'the default port' "$(head -c 21 "$tmp/port")" 'uopatchsrv: port 8888'
fails 1 "uopatchsrv: port $port: Address already in use" \
	./uopatchsrv -p "$port" "$tmp/many"
fails 1 "uopatchsrv: cannot read $tmp/none: No such file or directory" \
	./uopatchsrv "$tmp/none"
patch twice/uosa_win32_4-0-0 'Win32_AOS2D 7' Client.exe c0 c1
first=$tmp/twice/uosa_win32_4-0-0.rtp
fails 1 "uopatchsrv: $first: another tree has this name too" \
	./uopatchsrv "$tmp/sa" "$tmp/twice"
got=$(./uopatchsrv -r :4 2>&1)
is 'no host' "$? ${got%: *}" '1 uopatchsrv: '

finish uopatchsrv
