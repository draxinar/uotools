#!/bin/bash
#
# uortp-test.sh: test uortp.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=uopatch/cases.sh
. ./cases.sh
../scripts/testdata.sh client patches || exit 1
client=../testdata/client/client_1.25.35.exe
patches=../testdata/patches

usage='usage: uortp [-iv] file.rtp
       uortp -x [-T] [-iv] [-d dir] file.rtp'
prints "$usage" ./uortp -h
fails 2 "$usage" ./uortp
fails 2 "$usage" ./uortp a.rtp b.rtp
fails 2 "$usage" ./uortp -T a.rtp
fails 2 "$usage" ./uortp -d . a.rtp
fails 2 "./uortp: invalid option -- 'z'"$'\n'"$usage" ./uortp -z a.rtp
fails 1 "uortp: cannot read $tmp/a.rtp: No such file or directory" \
	./uortp "$tmp/a.rtp"
fails 1 "uortp: cannot read $tmp: Is a directory" ./uortp "$tmp"

# A patch that changes, adds and deletes files, without and with long names. It
# finds them in any case, and those that change get the case of the patch.
for opt in '' -l; do
	sample ${opt:+"$opt"}
	prints 'Client.exe            11 ->       18  (update, comp 36)
Art.mul                1 ->        1  (update, comp 23)
Music/Digital/New.mp3         1  (add)
Help/Index.htm         1  (add)
Body.def               0  (add)
Chat.enu               1  (add)
Cliloc.kor             1  (delete)
Options.kor            1  (delete)' ./uortp "$tmp/sample.rtp"
	ln "$tmp/sample/CLIENT.EXE" "$tmp/sample/link"
	chmod 750 "$tmp/sample/CLIENT.EXE"
	# only root can give a file away
	chown 1:1 "$tmp/sample/CLIENT.EXE" 2>"$tmp/out"
	owner=$(stat -c '%u:%g %a' "$tmp/sample/CLIENT.EXE")
	ln -s "$tmp/a" "$tmp/sample/CLIENT.EXE.tmp"
	prints '  Client.exe     [update] applied
  Art.mul        [update] skip (already current)
  Music/Digital/New.mp3 [add   ] applied
  Help/Index.htm [add   ] applied
  Body.def       [add   ] applied
  Chat.enu       [add   ] applied
  Cliloc.kor     [delete] applied
  Options.kor    [delete] skip (already current)' \
		./uortp -xv -d "$tmp/sample" "$tmp/sample.rtp"
	is 'the owner and the permissions of a patched file' \
		"$(stat -c '%u:%g %a' "$tmp/sample/Client.exe")" "$owner"
	is 'what an old .tmp was a link to' "$(cat "$tmp/a")" a
	is 'the files after a patch' "$(tree "$tmp/sample")" 'Body.def=
Chat.enu=a
Client.exe=hello there, world
Help/Index.htm=b
MUSIC/Digital/New.mp3=a
MUSIC/old.mp3=b
art.mul=b
link=hello world
options.kor=b'
	cp -r "$tmp/sample" "$tmp/again"
	prints '' ./uortp -x -d "$tmp/again" "$tmp/sample.rtp"
	same 'the files after a second time' "$tmp/again" "$tmp/sample"
	rm -r "$tmp/again"
done
prints 'client.exe            11 ->       18  (update, comp 36)
	old  1998-10-06 17:21:34  0db93b6c:08bb7f61
	new  1999-02-28 23:59:59  6e46162f:3717ee98
art.mul                1 ->        1  (update, comp 23)
	old  2001-02-03 04:05:06  00006100:00006100
	new  2001-02-03 04:05:06  00006200:00006200
music/digital/new.mp3         1  (add)
	new  2001-02-03 04:05:06  00006100:00006100
help/index.htm         1  (add)
	new  2001-02-03 04:05:06  00006200:00006200
body.def               0  (add)
	new  2001-02-03 04:05:06  00000000:00000000
chat.enu               1  (add)
	new  2001-02-03 04:05:06  00006100:00006100
cliloc.kor             1  (delete)
	old  2001-02-03 04:05:06  00006100:00006100
options.kor            1  (delete)
	old  2001-02-03 04:05:06  00006100:00006100' \
	./uortp -iv "$tmp/sample.rtp"
file "$tmp/i/CLIENT.EXE" 'hello world'
file "$tmp/i/art.mul" a
prints '' ./uortp -xi -d "$tmp/i" "$tmp/sample.rtp"
is 'the files with lowercase names' "$(tree "$tmp/i")" 'art.mul=b
body.def=
chat.enu=a
client.exe=hello there, world
help/index.htm=b
music/digital/new.mp3=a'

# A file that is missing or another version is left alone, and the others are
# still patched. The message about a file follows its line.
file "$tmp/part/login.cfg" x
file "$tmp/part/art.mul" a
./mkrtp gone.mul "$tmp/a" "$tmp/b" login.cfg "$tmp/a" "$tmp/b" \
	art.mul "$tmp/a" "$tmp/b" >"$tmp/part.rtp"
is 'the lines of a patch that fits in part' \
	"$(./uortp -xv -d "$tmp/part" "$tmp/part.rtp" 2>&1)" \
	"  gone.mul       [update] skip (file missing)
uortp: cannot update $tmp/part/gone.mul: the file is missing
  login.cfg      [update] skip (hash mismatch)
uortp: cannot update $tmp/part/login.cfg: the file is another version
  art.mul        [update] applied"
is 'the files after a patch that fits in part' "$(tree "$tmp/part")" \
	'art.mul=b
login.cfg=x'
fails 1 "uortp: cannot update $tmp/part/gone.mul: the file is missing
uortp: cannot update $tmp/part/login.cfg: the file is another version" \
	./uortp -x -d "$tmp/part" "$tmp/part.rtp"

# Failures to write leave the old file, and no part of the new one.
file "$tmp/full/art.mul" a
./mkrtp art.mul "$tmp/a" "$tmp/b" >"$tmp/art.rtp"
fails 1 "uortp: cannot update $tmp/full/art.mul: File too large" \
	limited 0 ./uortp -x -d "$tmp/full" "$tmp/art.rtp"
is 'the files after a failed write' "$(tree "$tmp/full")" art.mul=a
mkdir -p "$tmp/dir/art.mul"
fails 1 "uortp: cannot update $tmp/dir/art.mul: Is a directory" \
	./uortp -x -d "$tmp/dir" "$tmp/art.rtp"
# The directories in /proc have the size 0, as an empty file has.
./mkrtp sys - "$tmp/empty" >"$tmp/empty.rtp"
fails 1 'uortp: cannot add /proc/sys: Is a directory' \
	./uortp -x -d /proc "$tmp/empty.rtp"
fails 1 "uortp: cannot open $tmp/none: No such file or directory" \
	./uortp -x -d "$tmp/none" "$tmp/sample.rtp"
fails 1 "uortp: $tmp/dir: another program is patching it" \
	flock "$tmp/dir" ./uortp -x -d "$tmp/dir" "$tmp/sample.rtp"
if [ "$(id -u)" -ne 0 ]; then # root can write anywhere
	mkdir -m 555 "$tmp/ro"
	./mkrtp Music/New.mp3 - "$tmp/a" >"$tmp/folder.rtp"
	fails 1 "uortp: cannot add $tmp/ro/Music/New.mp3: Permission denied" \
		./uortp -x -d "$tmp/ro" "$tmp/folder.rtp"
	./mkrtp a "$tmp/a" - >"$tmp/delete.rtp"
	chmod 755 "$tmp/ro"
	file "$tmp/ro/a" a
	chmod 555 "$tmp/ro"
	fails 1 "uortp: cannot delete $tmp/ro/a: Permission denied" \
		./uortp -x -d "$tmp/ro" "$tmp/delete.rtp"
	chmod 755 "$tmp/ro"
	mv "$tmp/ro/a" "$tmp/ro/A"
	chmod 311 "$tmp/ro"
	fails 1 'uortp: cannot go on: Permission denied' \
		./uortp -x -d "$tmp/ro" "$tmp/delete.rtp"
	chmod 755 "$tmp/ro"
fi
fails 1 'uortp: cannot write standard output: No space left on device' \
	full ./uortp "$tmp/sample.rtp"

# Without options, the files are those in the current directory, and get the
# date of today.
mkdir "$tmp/here"
file "$tmp/here/art.mul" a
uortp=$PWD/uortp
(cd "$tmp/here" && "$uortp" -x "$tmp/art.rtp")
is 'the file in the current directory' "$(tree "$tmp/here")" art.mul=b
is 'the files of today' "$(find "$tmp/here" -name '*.*' -newer "$tmp/a")" \
	"$tmp/here/art.mul"

# -T gives files the date in the patch, in any time zone. Only patches with
# long names have odd seconds.
while read -r date opt; do
	file "$tmp/dated/new" x "$date"
	./mkrtp ${opt:+"$opt"} file - "$tmp/dated/new" >"$tmp/dated.rtp"
	rm -f "$tmp/dated/file"
	TZ=America/New_York ./uortp -x -T -d "$tmp/dated" "$tmp/dated.rtp"
	is "the date $date" \
		"$(TZ=UTC date -r "$tmp/dated/file" +%Y-%m-%dT%H:%M:%S)" "$date"
done <<'EOF'
1980-01-01T00:00:00
1999-12-31T23:59:58
2000-02-29T12:34:56
2000-03-01T00:00:00
2001-02-28T01:02:04
2001-03-01T01:02:04
2004-12-31T23:00:00
2005-08-11T12:38:02 -l
2005-08-11T12:38:03 -l
2043-12-31T23:59:59 -l
EOF

# damaged file message: check that a patch is refused, and does nothing.
damaged() {
	mkdir -p "$tmp/none"
	fails 1 "uortp: cannot read $1: $2" ./uortp -x -d "$tmp/none" "$1"
	is 'the files after a damaged patch' "$(tree "$tmp/none")" ''
}

# poke offset bytes [file]: write bytes at the offset into a copy of a patch, or
# of the sample.
poke() {
	cp "${3:-$tmp/sample.rtp}" "$tmp/bad.rtp"
	printf '%b' "$2" |
		dd of="$tmp/bad.rtp" bs=1 seek="$1" conv=notrunc 2>/dev/null
}

size=$(stat -c %s "$tmp/sample.rtp")
cut=0
for ((n = 0; n < size; n++)); do
	head -c "$n" "$tmp/sample.rtp" >"$tmp/bad.rtp"
	[ "$(./uortp "$tmp/bad.rtp" 2>&1)" = \
		"uortp: cannot read $tmp/bad.rtp: damaged or cut short" ] ||
		cut=$((cut + 1))
done
is 'cut patches that were read' "$cut" 0
printf 'MZ' >"$tmp/bad.rtp"
damaged "$tmp/bad.rtp" 'not a patch of RTPatch'
(cat "$tmp/sample.rtp" && printf x) >"$tmp/bad.rtp"
damaged "$tmp/bad.rtp" 'more data after the last entry'

# Versions 7.10 and 2.10 of the format, and flags for a password, for another
# way to install and for one more table.
sample
while read -r at bytes; do
	poke "$at" "$bytes"
	damaged "$tmp/bad.rtp" 'an unknown kind of patch'
done <<'EOF'
2 \xc6\x02
2 \xd2\x00
5 \x98
6 \x01
24 \x24
EOF
nosteps >"$tmp/bad.rtp"
prints "$(./uortp -v "$tmp/sample.rtp")" ./uortp -v "$tmp/bad.rtp"
for name in .. ../x x/../y ./x x//y $'x\ey' $'x\302\233y'; do
	./mkrtp "$name" - "$tmp/a" >"$tmp/bad.rtp"
	damaged "$tmp/bad.rtp" 'a bad file name'
done

# places bytes file: print where the bytes are in a file.
places() {
	LC_ALL=C grep -abo "$1" "$2" | cut -d : -f 1
}

# The entry of an update: its kind, its flags, the numbers of files, and the
# sizes of the data and of the new file.
./mkrtp file "$tmp/a" "$tmp/b" >"$tmp/a.rtp"
mapfile -t names < <(places file "$tmp/a.rtp")
while read -r at bytes message; do
	poke $((at)) "$bytes" "$tmp/a.rtp"
	damaged "$tmp/bad.rtp" "$message"
done <<'EOF'
35 \x54 an unknown kind of entry
34 \x00 an unknown kind of entry
46 \x0b an unknown kind of update
48 \x02 an entry for several files
49 \x02 an entry for several files
names[0]-8 \xff\xff\xff\xff a damaged size
names[1]+16 \xff\xff\xff\xff a damaged size
EOF

# There are two folders, so that the last one is 1. Each name has an end.
while read -r name n bytes; do
	at=$(places "$name" "$tmp/sample.rtp" | head -n 1)
	poke $((at + n)) "$bytes"
	damaged "$tmp/bad.rtp" 'damaged or cut short'
done <<'EOF'
Help.Index.htm 15 \x02
Music.Digital 13 x
Body.def 8 xxxxxx
EOF

# Data without its mark, and a file with another second hash than the patch has.
file "$tmp/hash/file" a
for at in $(places $'\xb5\x9c' "$tmp/a.rtp") $((names[1] + 30)); do
	poke "$at" '\x01' "$tmp/a.rtp"
	fails 1 "uortp: cannot update $tmp/hash/file: damaged data" \
		./uortp -x -d "$tmp/hash" "$tmp/bad.rtp"
done
is 'the file after damaged data' "$(tree "$tmp/hash")" file=a

# A file can be without a date.
poke $((names[1] + 20)) '\x00\x00' "$tmp/a.rtp"
prints 'file                   1 ->        1  (update, comp 23)
	old  2001-02-03 04:05:06  00006100:00006100
	new  no date  00006200:00006200' ./uortp -v "$tmp/bad.rtp"
prints '' ./uortp -x -T -d "$tmp/hash" "$tmp/bad.rtp"
is 'a file without a date' "$(find "$tmp/hash" -name file -newer "$tmp/a")" \
	"$tmp/hash/file"

# The table of a code has room for each byte once.
bits=$(printf '00 01100001%.0s' 1 2 && printf '01 01100001%.0s' {3..256})
file "$tmp/a256" "$(printf 'a%.0s' {1..256})"
file "$tmp/a257" "$(printf 'a%.0s' {1..257})"
./mkrtp -c -b "$bits 1 0000000 0 000000" a - "$tmp/a256" >"$tmp/table.rtp"
prints '' ./uortp -x -d "$tmp/hash" "$tmp/table.rtp"
same 'a file from a full table' "$tmp/hash/a" "$tmp/a256"
./mkrtp -c -b "${bits}01 01100001 1 0000000 0 000000" a - "$tmp/a257" \
	>"$tmp/table.rtp"
fails 1 "uortp: cannot add $tmp/hash/a: damaged data" \
	./uortp -x -d "$tmp/hash" "$tmp/table.rtp"

# Damaged data leaves the file, and the others are still patched.
data=$(places $'\xb5\x9c' "$tmp/sample.rtp" | head -n 1)
poke $((data + 20)) x
sample -l
fails 1 "uortp: cannot update $tmp/sample/CLIENT.EXE: damaged data" \
	./uortp -x -d "$tmp/sample" "$tmp/bad.rtp"
is 'the files after damaged data' "$(tree "$tmp/sample")" 'Body.def=
CLIENT.EXE=hello world
Chat.enu=a
Help/Index.htm=b
MUSIC/Digital/New.mp3=a
MUSIC/old.mp3=b
art.mul=b
options.kor=b'

# try kind name: apply the patch of a case.
try() {
	local verb=add got want

	case $1 in
	*diff) verb=update ;;
	esac
	got=$(./uortp -xv -d "$tmp/case" "$tmp/case.rtp" 2>&1)
	want=$(printf '  %-14s [%-6s] applied' file "$verb")
	case $1 in
	!*) want="${want/applied/failed}
uortp: cannot $verb $tmp/case/file: damaged data" ;;
	*) same "$1: $2" "$tmp/case/file" "$tmp/new" ;;
	esac
	is "$1: $2" "$got" "$want"
}
cases try

# Every patch reads to its end, and the files that they add have the size
# and the hash that the patch gives them.
is 'the entries of every patch' "$(outcomes "$patches")" \
	'957 add   ] applied
323 delete] skip (already current)
836 update] skip (file missing)'

# The first patches after The Second Age, on the client alone.
mkdir "$tmp/t2a"
cp "$client" "$tmp/t2a/client.exe"
for v in 1-25-35g 1-25-35h 1-25-35i 1-25-36 1-25-36a 1-25-36b 1-25-36c \
	1-25-36d 1-25-36e 1-25-36f 1-25-36g 1-25-36h 1-25-37; do
	sparse "$tmp/t2a" "$patches/$v.rtp"
done | grep -vE 'applied$|\(file missing\)$|\(already current\)$' >"$tmp/out"
is 'what else uortp says of these patches' "$(cat "$tmp/out")" ''
is 'client.exe 1.25.37' "$(sha1sum <"$tmp/t2a/client.exe")" \
	'8c63cbe9b9fd2c2056272d19a76211b7c6c03f1a  -'

finish uortp
