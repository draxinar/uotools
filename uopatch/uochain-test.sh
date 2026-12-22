#!/bin/bash
#
# uochain-test.sh: test uochain.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=uopatch/cases.sh
. ./cases.sh
../scripts/testdata.sh client patches || exit 1

usage='usage: uochain dir tree ...
       uochain [-v] -V version dir tree ...
       uochain [-v] -c outdir [-V version] dir tree ...
       uochain [-v] -s outdir [-V version] dir tree ...'
prints "$usage" ./uochain -h
fails 2 "$usage" ./uochain
fails 2 "$usage" ./uochain dir
fails 2 "$usage" ./uochain -c a -s b dir tree
fails 2 "$usage" ./uochain -v dir tree
fails 2 "./uochain: invalid option -- 'z'"$'\n'"$usage" ./uochain -z dir tree

# Three lines of patches. 2.0.0f comes before 2.0.0e1, which takes it back,
# 2.0.0a leaves client.exe alone, and the number 5 is not used.
patch gold/gold_win32_2-0-0 'Win32_UO_Gold 1\n' \
	Client.exe c0 c1 Art.mul a0 a1 login.cfg l0 l1
patch gold/gold_win32_2-0-0a 'Win32_UO_Gold 2 \r\n' \
	Art.mul a1 a2 login.cfg l1 l2 Body.def - b2
patch gold/gold_win32_2-0-0f 'Win32_UO_Gold\t3' \
	Client.exe c1 c3 Body.def b2 b3
patch gold/gold_win32_2-0-0e1 '\nWin32_UO_Gold 4\n' \
	Client.exe c3 c1 Body.def b3 -
patch gold/gold_win32_2-0-1_1 'Win32_UO_Gold 6\n' \
	Client.exe c1 c6 Music/New.mp3 - m6
patch gold/gold_win32_2-0-2 'Win32_UO_Gold 7\n' Client.exe c6 c7
patch aos/aos2d_win32_2-0-2 'Win32_AOS2D 1\n' client.exe c6 c7 art.mul a2 a7
patch aos/aos2d_win32_3-0-0 'Win32_AOS2D 2\nWin32_UOSA 0\n' client.exe c7 c8
patch sa/uosa_win32_4-0-0 'Win32_UOSA 1\n' client.exe c8 c9
trees=("$tmp/gold" "$tmp/aos" "$tmp/sa")

disc
cp -rp "$tmp/disc" "$tmp/before"
prints "2.0.0      Win32_UO_Gold 1  $tmp/gold/gold_win32_2-0-0.rtp
2.0.0a     Win32_UO_Gold 2  $tmp/gold/gold_win32_2-0-0a.rtp
2.0.0f     Win32_UO_Gold 3  $tmp/gold/gold_win32_2-0-0f.rtp
2.0.0e1    Win32_UO_Gold 4  $tmp/gold/gold_win32_2-0-0e1.rtp
2.0.1_1    Win32_UO_Gold 6  $tmp/gold/gold_win32_2-0-1_1.rtp
2.0.2      Win32_UO_Gold 7  $tmp/gold/gold_win32_2-0-2.rtp
3.0.0      Win32_AOS2D 2  $tmp/aos/aos2d_win32_3-0-0.rtp
4.0.0      Win32_UOSA 1  $tmp/sa/uosa_win32_4-0-0.rtp" \
	./uochain "$tmp/disc" "${trees[@]}"

prints '' ./uochain -c "$tmp/clients" "$tmp/disc" "${trees[@]}"
is 'the clients' "$(tree "$tmp/clients")" 'client_2.0.0.exe=c1
client_2.0.0e1.exe=c1
client_2.0.0f.exe=c3
client_2.0.1_1.exe=c6
client_2.0.2.exe=c7
client_3.0.0.exe=c8
client_4.0.0.exe=c9'
prints "$tmp/gold/gold_win32_2-0-0.rtp
  Client.exe     [update] applied
$tmp/gold/gold_win32_2-0-0a.rtp
$tmp/gold/gold_win32_2-0-0f.rtp
  Client.exe     [update] applied" \
	./uochain -v -c "$tmp/some" -V 2.0.0f "$tmp/disc" "${trees[@]}"
is 'the clients up to a version' "$(tree "$tmp/some")" 'client_2.0.0.exe=c1
client_2.0.0f.exe=c3'
prints "$tmp/gold/gold_win32_2-0-0.rtp
  Client.exe     [update] applied
  Art.mul        [update] applied
  login.cfg      [update] applied" \
	./uochain -v -s "$tmp/one" -V 2.0.0 "$tmp/disc" "${trees[@]}"
is 'the files up to a version' "$(files "$tmp/one")" '2.0.0/Art.mul=a1
2.0.0/Client.exe=c1
2.0.0/login.cfg=l1'
is 'the date of a saved client' "$(dated "$tmp/some/client_2.0.0.exe")" \
	'2001-02-03 04:05:06'
is 'the date of a saved file' "$(dated "$tmp/one/2.0.0/Art.mul")" \
	'2001-02-03 04:05:06'
prints '' ./uochain -s "$tmp/all" "$tmp/disc" "${trees[@]}"
is 'the files of all versions' "$(files "$tmp/all")" '2.0.0/Art.mul=a1
2.0.0/Client.exe=c1
2.0.0/login.cfg=l1
2.0.0a/Art.mul=a2
2.0.0a/Body.def=b2
2.0.0a/login.cfg=l2
2.0.0e1/Client.exe=c1
2.0.0f/Body.def=b3
2.0.0f/Client.exe=c3
2.0.1_1/Client.exe=c6
2.0.1_1/Music/New.mp3=m6
2.0.2/art.mul=a7
2.0.2/client.exe=c7
3.0.0/client.exe=c8
4.0.0/client.exe=c9'
prints $'Win32_UO_Shared 0\r\nWin32_UO_Gold 3\r' cat "$tmp/all/2.0.0f/Verinfo"
same 'the client that was only read' "$tmp/disc" "$tmp/before"

# Patch in place, first within a line, then across lines.
prints "$tmp/gold/gold_win32_2-0-0.rtp
  Client.exe     [update] applied
  Art.mul        [update] applied
  login.cfg      [update] applied" \
	./uochain -v -V 2.0.0 "$tmp/disc" "${trees[@]}"
prints $'Win32_UO_Shared 0\r\nWin32_UO_Gold 1\r' cat "$tmp/disc/Verinfo"
prints '' ./uochain -V 2.0.0e1 "$tmp/disc" "${trees[@]}"
is 'the files of 2.0.0e1' "$(files "$tmp/disc")" 'Art.mul=a2
Client.exe=c1
login.cfg=l2'
is 'the date of a file' "$(dated "$tmp/disc/Client.exe")" \
	'2001-02-03 04:05:06'
prints '' ./uochain -V 4.0.0 "$tmp/disc" "${trees[@]}"
is 'the files of 4.0.0' "$(files "$tmp/disc")" 'Music/New.mp3=m6
art.mul=a7
client.exe=c9
login.cfg=l2'
prints $'Win32_UO_Shared 0\r\nWin32_AOS2D 2\r\nWin32_UOSA 1\r' \
	cat "$tmp/disc/Verinfo"
cp -rp "$tmp/disc" "$tmp/done"
prints '' ./uochain -V 4.0.0 "$tmp/disc" "${trees[@]}"
same 'the files of 4.0.0 a second time' "$tmp/disc" "$tmp/done"

# There is no way back, or past a lost patch.
patch lost/uosa_win32_4-0-1 'Win32_UOSA 2\n' client.exe c9 c10
patch lost/uosa_win32_4-0-2 'Win32_UOSA 3\n' client.exe c10 c11
rm "$tmp/lost/uosa_win32_4-0-1.rtp"
lost="uochain: $tmp/lost/uosa_win32_4-0-1.rtp: No such file or directory"
fails 1 "$lost" ./uochain -V 4.0.2 "$tmp/disc" "${trees[@]}" "$tmp/lost"
first=$tmp/gold/gold_win32_2-0-0.rtp
fails 1 "uochain: $first: it starts from another client.exe" \
	./uochain -V 2.0.0 "$tmp/disc" "${trees[@]}"
fails 1 'uochain: 9.9: no patch makes this version' \
	./uochain -V 9.9 "$tmp/disc" "${trees[@]}"
patch other/other_win32_4-0-2 'Win32_Other 1' client.exe x1 x2
fails 1 "$lost" \
	./uochain -V 4.0.2 "$tmp/disc" "$tmp/other" "${trees[@]}" "$tmp/lost"
patch same/a/3-0-0 'Win32_AOS2D 2\nWin32_UOSA 1' client.exe c7 c9
patch same/b/4-0-0 'Win32_UOSA 1' client.exe c5 c6
fails 1 "uochain: $tmp/same/b/4-0-0.rtp: it starts from another client.exe" \
	./uochain -V 4.0.0 "$tmp/disc" "$tmp/same/a" "$tmp/same/b"
same 'the files after a refusal' "$tmp/disc" "$tmp/done"

# at file number: make $tmp/disc a client whose client.exe is a version, with
# the numbers of verinfo.
at() {
	disc
	file "$tmp/disc/CLIENT.EXE" "$1"
	verinfo "$2"
}

# A lost patch on the way counts too if it is in an earlier line, or if there
# is a way around it.
patch around/g/1-0-0 'Win32_G 1' client.exe c0 c1
patch around/g/1-0-1 'Win32_G 2' client.exe c1 c3
patch around/a/2-0-0 'Win32_A 1' client.exe c1 a1
patch around/a/2-0-1 'Win32_A 2' client.exe a1 c3
patch around/a/2-0-2 'Win32_A 3' client.exe c3 a3
patch around/b/3-0-0 'Win32_B 1' client.exe a1 b1
ways=("$tmp/around/a" "$tmp/around/g" "$tmp/around/b")
disc
cp -rp "$tmp/disc" "$tmp/around/before"
mv "$tmp/around/a/2-0-1.rtp" "$tmp/around/lost"
lost="uochain: $tmp/around/a/2-0-1.rtp: No such file or directory"
fails 1 "$lost" ./uochain -V 2.0.2 "$tmp/disc" "${ways[@]}"
same 'the client before a way around' "$tmp/disc" "$tmp/around/before"
fails 1 "$lost" ./uochain -c "$tmp/around/c" -V 2.0.2 "$tmp/disc" "${ways[@]}"
is 'what is saved before a way around' \
	"$([ -e "$tmp/around/c" ] && ls -A "$tmp/around/c")" ''
./uochain "$tmp/disc" "${ways[@]}" >"$tmp/out" 2>&1
is 'the versions around a lost patch' "$? $(sed 's/  .*//' "$tmp/out")" \
	"1 1.0.0
1.0.1
2.0.0
2.0.2
3.0.0
$lost"
prints '' ./uochain -V 3.0.0 "$tmp/disc" "${ways[@]}"

# If the patch at which the way enters a line is lost, no other place there
# will do.
mv "$tmp/around/lost" "$tmp/around/a/2-0-1.rtp"
rm "$tmp/around/a/2-0-0.rtp"
lost="uochain: $tmp/around/a/2-0-0.rtp: No such file or directory"
both="$lost
uochain: $tmp/around/a/2-0-1.rtp: No such file or directory"
disc
for want in "$lost" "$both"; do
	fails 1 "$want" ./uochain -V 2.0.2 "$tmp/disc" "${ways[@]}"
	fails 1 "$lost" ./uochain -V 2.0.0 "$tmp/disc" "${ways[@]}"
	is 'the lost patches before the place to change' \
		"$(./uochain "$tmp/disc" "${ways[@]}" 2>&1 >/dev/null)" "$want"
	rm -f "$tmp/around/a/2-0-1.rtp"
done
patch side/side_win32_5-0-0 'Win32_Side 1' client.exe c1 s1

# So with the last one in the first line, even if that leaves client.exe alone.
mv "$tmp/gold/gold_win32_2-0-0a.rtp" "$tmp/lost"
fails 1 "uochain: $tmp/gold/gold_win32_2-0-0a.rtp: No such file or directory" \
	./uochain -V 5.0.0 "$tmp/disc" "$tmp/gold" "$tmp/side"
mv "$tmp/lost/gold_win32_2-0-0a.rtp" "$tmp/gold"
mv "$first" "$tmp/lost"
fails 1 "uochain: $first: No such file or directory" \
	./uochain -V 2.0.0f "$tmp/disc" "$tmp/gold"
mv "$tmp/lost/gold_win32_2-0-0.rtp" "$tmp/gold"

# Of two lines that have the version, only the first counts.
patch both/a/1-0-0 'Win32_A 1' client.exe c0 c1
patch both/a/1-0-1 'Win32_A 2' client.exe c1 c2 art.mul a0 a1
patch both/a/1-0-2 'Win32_A 3' client.exe c2 c3
patch both/b/1-0-1 'Win32_B 1' client.exe c1 c2 login.cfg l0 l1
patch both/b/1-0-2 'Win32_B 2' client.exe c2 c3
mv "$tmp/both/b/1-0-1.rtp" "$tmp/both/lost"
prints '' ./uochain -V 1.0.2 "$tmp/disc" "$tmp/both/a" "$tmp/both/b"
is 'the files of the first line' "$(files "$tmp/disc")" 'art.mul=a1
client.exe=c3
login.cfg=l0'
mv "$tmp/both/lost" "$tmp/both/b/1-0-1.rtp"
at c1 'Win32_B 0'
prints '' ./uochain -V 1.0.1 "$tmp/disc" "$tmp/both/b" "$tmp/both/a"
is 'the files of the very first patch' "$(files "$tmp/disc")" 'art.mul=a0
client.exe=c2
login.cfg=l1'
rm "$tmp/both/a/1-0-1.rtp"
lost="uochain: $tmp/both/a/1-0-1.rtp: No such file or directory"
for number in 0 1; do
	at c$number "Win32_A $number"
	cp -rp "$tmp/disc" "$tmp/both/$number"
	fails 1 "$lost" ./uochain -V 1.0.2 "$tmp/disc" "$tmp/both/a" \
		"$tmp/both/b"
	same "the client from Win32_A $number" "$tmp/disc" "$tmp/both/$number"
done

# The patch right after the client is named as well when it is lost, also if the
# one that made the client is. One further back does not matter, even if verinfo
# is empty.
patch next/2-0-0 'Win32_UO_Gold 1' client.exe c0 c1
patch next/2-0-1 'Win32_UO_Gold 2' client.exe c1 c2
patch next/2-0-2 'Win32_UO_Gold 3' client.exe c2 c3
rm "$tmp/next/2-0-0.rtp"
at c2 ''
prints '' ./uochain -V 2.0.2 "$tmp/disc" "$tmp/next"
lost="uochain: $tmp/next/2-0-0.rtp: No such file or directory"
for number in 0 1; do
	at c$number "Win32_UO_Gold $number"
	fails 1 "$lost" ./uochain "$tmp/disc" "$tmp/next"
	fails 1 "$lost" ./uochain -c "$tmp/none" "$tmp/disc" "$tmp/next"
	fails 1 "$lost" ./uochain -V 2.0.2 "$tmp/disc" "$tmp/next"
	rm -f "$tmp/next/2-0-1.rtp"
	lost="uochain: $tmp/next/2-0-1.rtp: No such file or directory"
done

# If both files of a patch are gone, uochain names the one after it.
for i in 1 2 3 4; do
	patch gap/2-0-$i "Win32_UO_Gold $i" client.exe c$((i - 1)) c$i
done
rm "$tmp"/gap/2-0-2.{rtp,pat}
patch gap/2-0-5 'Win32_UO_Gold 5' client.exe c4 c1
patch round/3-0-0 'Win32_AOS2D 1' client.exe c1 c3
gap="uochain: $tmp/gap/2-0-3.rtp: it starts from another client.exe"
for number in 1 0; do
	at c$number "Win32_UO_Gold $number"
	./uochain "$tmp/disc" "$tmp/gap" >"$tmp/out" 2>&1
	is 'the versions before a gap' "$? $(cat "$tmp/out")" \
		"1 2.0.1      Win32_UO_Gold 1  $tmp/gap/2-0-1.rtp
$gap"
done
fails 1 "$gap" ./uochain -c "$tmp/gap/c" "$tmp/disc" "$tmp/gap"
is 'the clients before a gap' "$(tree "$tmp/gap/c")" client_2.0.1.exe=c1
fails 1 "$gap" ./uochain -V 2.0.4 "$tmp/disc" "$tmp/gap"
fails 1 "$gap" ./uochain -V 2.0.4 "$tmp/disc" "$tmp/gap" "$tmp/round"
prints '' ./uochain -V 2.0.1 "$tmp/disc" "$tmp/gap"

# While another program patches the client, uochain only reads it.
disc
fails 1 "uochain: $tmp/disc: another program is patching it" \
	flock "$tmp/disc" ./uochain -V 2.0.1 "$tmp/disc" "$tmp/gap"
prints '' flock "$tmp/disc" \
	./uochain -s "$tmp/gap/s" -V 2.0.1 "$tmp/disc" "$tmp/gap"

# starts why version: check at which version the list for $tmp/disc starts.
starts() {
	is "the first version $1" \
		"$(./uochain "$tmp/disc" "${trees[@]}" | sed 's/ .*//;q')" "$2"
}

# A patch that was interrupted is applied again. The file that it changed
# before keeps its name.
at c1 'Win32_UO_Gold 0'
prints '' ./uochain -V 2.0.0 "$tmp/disc" "${trees[@]}"
is 'the files after an interruption' "$(files "$tmp/disc")" 'Art.mul=a1
CLIENT.EXE=c1
login.cfg=l1'
at c1 'Win32_UO_Gold 3'
starts 'after an interrupted step back' 2.0.0e1
at c6 'Win32_UO_Gold 4'
file "$tmp/disc/art.mul" a2
prints '' ./uochain -V 3.0.0 "$tmp/disc" "${trees[@]}"
is 'the files after an interruption before a change of line' \
	"$(files "$tmp/disc")" 'Music/New.mp3=m6
art.mul=a7
client.exe=c8
login.cfg=l0'

# Of two files whose names differ in case only, each keeps its own.
for name in ART.MUL art.mul; do
	disc
	rm "$tmp/disc/art.mul"
	file "$tmp/disc/$name" a0
	file "$tmp/disc/ART.MUL" a0
	file "$tmp/disc/art.mul" mine
	./uochain -V 3.0.0 "$tmp/disc" "${trees[@]}" >"$tmp/out" 2>&1
	is 'the art.mul beside ART.MUL' "$(cat "$tmp/disc/art.mul")" mine
done

# A client enters another line at the patch that made its client.exe, if there
# is one, whether the patch was interrupted or not.
for number in 6 7; do
	at c7 "Win32_UO_Gold $number"
	file "$tmp/disc/art.mul" a2
	prints '' ./uochain -V 3.0.0 "$tmp/disc" "${trees[@]}"
	is "the files of 3.0.0 from Win32_UO_Gold $number" \
		"$(files "$tmp/disc")" 'art.mul=a7
client.exe=c8
login.cfg=l0'
done

# It leaves its line after the last patch with that client.exe.
want='Art.mul=a2
Body.def=b2
client.exe=s1
login.cfg=l2'
disc
prints '' ./uochain -V 5.0.0 "$tmp/disc" "$tmp/gold" "$tmp/side"
is 'the files of 5.0.0' "$(files "$tmp/disc")" "$want"
disc
prints '' ./uochain -V 2.0.0 "$tmp/disc" "$tmp/gold"
prints '' ./uochain -V 5.0.0 "$tmp/disc" "$tmp/gold" "$tmp/side"
is 'the files of 5.0.0 in two runs' "$(files "$tmp/disc")" "$want"

# It enters another line at the first patch that fits, whatever the names are.
patch enter/a/2-0-0 'Win32_A 1' client.exe c0 c1
patch enter/a/2-0-1 'Win32_A 2' client.exe c1 c4
patch enter/a/2-0-2 'Win32_A 3' client.exe c4 c5
patch enter/b/3-0-0f 'Win32_B 1' client.exe c1 c2
patch enter/b/3-0-0e 'Win32_B 2' client.exe c2 c1
patch enter/b/3-0-1 'Win32_B 3' client.exe c1 c3
disc
is 'the versions of another line' \
	"$(./uochain "$tmp/disc" "$tmp/enter/a" "$tmp/enter/b" |
	sed 's/ .*//')" '2.0.0
2.0.1
3.0.0f
2.0.2
3.0.0e
3.0.1'

# What the user has changed since the last patch stays.
disc
prints '' ./uochain -V 2.0.1_1 "$tmp/disc" "${trees[@]}"
file "$tmp/disc/Music/New.mp3" mine
file "$tmp/disc/login.cfg" mine
cp -rp "$tmp/disc" "$tmp/mine"
prints '' ./uochain -V 2.0.1_1 "$tmp/disc" "${trees[@]}"
same 'the files of the same version' "$tmp/disc" "$tmp/mine"
prints '' ./uochain -V 2.0.2 "$tmp/disc" "${trees[@]}"
is 'the files with those of the user' "$(files "$tmp/disc")" 'Art.mul=a2
Client.exe=c7
Music/New.mp3=mine
login.cfg=mine'

# Without a verinfo that agrees with client.exe, the way starts with the patch
# that made client.exe, or else with one that updates it. The numbers that
# were wrong go.
at c3 'Win32_UO_Shared 0\nWin32_UO_Gold 0'
starts 'with a wrong number' 2.0.0f
at c3 'Win32_AOS2D 9\nWin32_UO_Shared 0'
prints '' ./uochain -V 2.0.0e1 "$tmp/disc" "${trees[@]}"
prints $'Win32_UO_Shared 0\r\nWin32_UO_Gold 4\r' cat "$tmp/disc/Verinfo"
at c7 'Win32_AOS2D 9'
starts 'in the line of verinfo' 2.0.2
is 'the line of verinfo' \
	"$(./uochain "$tmp/disc" "${trees[@]}" | awk '{ print $2; exit }')" \
	Win32_AOS2D
rm "$tmp/disc/Verinfo"
starts 'without verinfo' 2.0.2
prints '' ./uochain -V 2.0.2 "$tmp/disc" "$tmp/gold"
prints $'Win32_UO_Gold 7\r' cat "$tmp/disc/verinfo"
rm "$tmp/disc/verinfo"
rm "$tmp/disc/art.mul" "$tmp/disc/login.cfg"
prints '' ./uochain -c "$tmp/alone" "$tmp/disc" "$tmp/gold"
is 'the clients from client.exe alone' "$(tree "$tmp/alone")" \
	client_2.0.2.exe=c7
file "$tmp/disc/CLIENT.EXE" c0
starts 'of a client from a disc' 2.0.0
file "$tmp/disc/CLIENT.EXE" x
fails 1 "uochain: $tmp/disc: no patch starts from its client.exe" \
	./uochain "$tmp/disc" "${trees[@]}"
rm "$tmp/disc/CLIENT.EXE"
fails 1 "uochain: $tmp/disc/client.exe: No such file or directory" \
	./uochain "$tmp/disc" "${trees[@]}"

# Each number of verinfo counts for itself. One of a line that the client has
# left leads nowhere.
for numbers in 'Win32_UO_Gold 1\nWin32_AOS2D 2\nWin32_UOSA 0' \
	'Win32_AOS2D 2\nWin32_UOSA 0\nWin32_UO_Gold 2'; do
	at c8 "$numbers"
	is "the versions after $numbers" \
		"$(./uochain "$tmp/disc" "${trees[@]}" | sed 's/ .*//')" '3.0.0
4.0.0'
done
patch only/2-0-1 'Win32_UO_Gold 1' art.mul a0 a1
disc
prints '' ./uochain -V 2.0.1 "$tmp/disc" "$tmp/only"
is 'the files of a patch without client.exe' "$(files "$tmp/disc")" \
	'CLIENT.EXE=c0
art.mul=a1
login.cfg=l0'

# A patch can leave its last steps to the client, in the file patpat.def. The
# client takes them when it finds that, so it comes last.
def='moveandreplacefile uopatch.exe uopatch.bin\r
changepatchnumber Win32_UO_Gold 2\r
'
patch def/4-0-0 'Win32_UO_Gold 1' patpat.def - "$def" client.exe c0 c1 \
	uopatch.bin - p1
patch def/4-0-1 'Win32_UO_Gold 3' client.exe c1 c2 login.cfg l0 l1
disc
file "$tmp/disc/UOPatch.exe" p0
prints '' ./uochain -s "$tmp/steps" "$tmp/disc" "$tmp/def"
is 'the files with the last steps' "$(files "$tmp/steps")" '4.0.0/client.exe=c1
4.0.0/uopatch.exe=p1
4.0.1/client.exe=c2
4.0.1/login.cfg=l1'
prints $'Win32_UO_Shared 0\r\nWin32_UO_Gold 2\r' cat "$tmp/steps/4.0.0/Verinfo"
prints "$tmp/def/4-0-0.rtp
  client.exe     [update] applied
  uopatch.bin    [add   ] applied
  patpat.def     [add   ] applied
  uopatch.exe    [update] from uopatch.bin" \
	./uochain -v -V 4.0.0 "$tmp/disc" "$tmp/def"
prints $'Win32_UO_Shared 0\r\nWin32_UO_Gold 2\r' cat "$tmp/disc/Verinfo"
is 'the versions after the last steps' \
	"$(./uochain "$tmp/disc" "$tmp/def" | sed 's/ .*//')" '4.0.0
4.0.1'
prints '' ./uochain -V 4.0.0 "$tmp/disc" "$tmp/def"
prints '' ./uochain -V 4.0.1 "$tmp/disc" "$tmp/def"
left='art.mul=a0
client.exe=c2
login.cfg=l1
uopatch.exe=p1'
is 'the files after the last steps' "$(files "$tmp/disc")" "$left"

# An interruption can come before or after each of these steps.
for number in 0 1 2; do
	at c1 "Win32_UO_Gold $number"
	file "$tmp/disc/patpat.def" "$def"
	if [ "$number" = 2 ]; then
		file "$tmp/disc/uopatch.exe" p1
	else
		file "$tmp/disc/UOPatch.exe" p0
		file "$tmp/disc/uopatch.bin" p1
	fi
	prints '' ./uochain -V 4.0.1 "$tmp/disc" "$tmp/def"
	is "the files after an interruption at $number" \
		"$(files "$tmp/disc")" "$left"
	prints $'Win32_UO_Gold 3\r' cat "$tmp/disc/Verinfo"
done

# A file that does not fit is left alone and reported, unless a later patch
# finds it right.
disc
file "$tmp/disc/art.mul" x
file "$tmp/disc/login.cfg" l2
want="uochain: $tmp/disc/art.mul: the file is another version"
fails 1 "$want" \
	./uochain -s "$tmp/unfit" -V 2.0.0f "$tmp/disc" "${trees[@]}"
is 'what is saved without one that does not fit' "$(files "$tmp/unfit")" \
	'2.0.0/Client.exe=c1
2.0.0a/Body.def=b2
2.0.0a/login.cfg=l2
2.0.0f/Body.def=b3
2.0.0f/Client.exe=c3'
fails 1 "$want" ./uochain -V 2.0.0f "$tmp/disc" "${trees[@]}"
is 'the files with one that does not fit' "$(files "$tmp/disc")" 'Body.def=b3
Client.exe=c3
art.mul=x
login.cfg=l2'
disc
rm "$tmp/disc/art.mul"
fails 1 "uochain: $tmp/disc/Art.mul: the file is missing" \
	./uochain -V 2.0.0f "$tmp/disc" "${trees[@]}"

# A failure stops the walk after the last whole patch.
patch bad/2-0-0 'Win32_UO_Gold 1' client.exe c0 c1
patch bad/2-0-0a 'Win32_UO_Gold 2' client.exe c1 c2
data=$(LC_ALL=C grep -abo $'\xb5\x9c' "$tmp/bad/2-0-0a.rtp" | cut -d: -f1)
printf x | dd of="$tmp/bad/2-0-0a.rtp" bs=1 seek=$((data + 20)) \
	conv=notrunc 2>/dev/null
disc
fails 1 "uochain: $tmp/bad/2-0-0a.rtp: damaged data" \
	./uochain -V 2.0.0a "$tmp/disc" "$tmp/bad"
prints $'Win32_UO_Shared 0\r\nWin32_UO_Gold 1\r' cat "$tmp/disc/Verinfo"

# The files that do not fit are named then, too.
disc
patch late/2-0-0 'Win32_UO_Gold 1' client.exe c0 c1 art.mul x y
cp "$tmp/bad/2-0-0a."* "$tmp/late"
fails 1 "uochain: $tmp/disc/art.mul: the file is another version
uochain: $tmp/late/2-0-0a.rtp: damaged data" \
	./uochain -V 2.0.0a "$tmp/disc" "$tmp/late"
head -c 99 "$tmp/gold/gold_win32_2-0-0a.rtp" >"$tmp/bad/2-0-0a.rtp"
fails 1 "uochain: $tmp/bad/2-0-0a.rtp: damaged or cut short" \
	./uochain -V 2.0.0a "$tmp/disc" "$tmp/bad"
disc

# It ends the list, and the walk to the last version.
./uochain "$tmp/disc" "$tmp/bad" >"$tmp/out" 2>&1
is 'the versions before a damaged patch' "$? $(cat "$tmp/out")" \
	"1 2.0.0      Win32_UO_Gold 1  $tmp/bad/2-0-0.rtp
uochain: $tmp/bad/2-0-0a.rtp: damaged or cut short"
fails 1 "uochain: $tmp/bad/2-0-0a.rtp: damaged or cut short" \
	./uochain -c "$tmp/part" "$tmp/disc" "$tmp/bad"
is 'the clients before a damaged patch' "$(ls "$tmp/part")" client_2.0.0.exe
prints '' ./uochain -V 2.0.0 "$tmp/disc" "$tmp/bad"
disc
fails 1 "uochain: $tmp/disc/CLIENT.EXE: File too large" \
	limited 0 ./uochain -V 2.0.0a "$tmp/disc" "${trees[@]}"
same 'the files after a failed write' "$tmp/disc" "$tmp/before"
fails 1 "uochain: $first/client_2.0.0.exe: Not a directory" \
	./uochain -c "$first" "$tmp/disc" "${trees[@]}"
rm "$tmp/disc/art.mul"
mkdir "$tmp/disc/art.mul"
fails 1 "uochain: $tmp/disc/art.mul: Is a directory" \
	./uochain -s "$tmp/part" "$tmp/disc" "${trees[@]}"
disc
fails 1 'uochain: standard output: No space left on device' \
	full ./uochain "$tmp/disc" "${trees[@]}"
prints '' ./uochain -V 2.0.0 "$tmp/disc" "${trees[@]}"
verinfo 'Win32_UO_Gold 0'
fails 1 "uochain: $tmp/disc/Verinfo: File too large" \
	limited 0 ./uochain -V 2.0.0 "$tmp/disc" "${trees[@]}"
disc

# The first of two trees with the same patch counts, unless it lost that.
patch two/2-0-0 'Win32_UO_Gold 1' client.exe c0 c1
patch two/2-0-0a 'Win32_UO_Gold 2' client.exe c1 c2
patch two/--best 'Win32_UO_Gold 8' client.exe c7 c8
rm "$tmp/two/2-0-0a.rtp"
is 'two trees with a patch' \
	"$(./uochain "$tmp/disc" "$tmp/two" "$tmp/gold" | sed -n '1,2p;$p')" \
	"2.0.0      Win32_UO_Gold 1  $tmp/two/2-0-0.rtp
2.0.0a     Win32_UO_Gold 2  $tmp/gold/gold_win32_2-0-0a.rtp
--best     Win32_UO_Gold 8  $tmp/two/--best.rtp"

# In one tree it is the first by name.
patch same/one/b 'Win32_UO_Gold 1' client.exe c0 b1
patch same/one/a 'Win32_UO_Gold 1' client.exe c0 a1
prints "a          Win32_UO_Gold 1  $tmp/same/one/a.rtp" \
	./uochain "$tmp/disc" "$tmp/same/one"

# Of two ways of the same length, the first tree's comes first.
patch ways/a/1-0-0 'Win32_A 1' client.exe c0 a1
patch ways/b/1-0-1 'Win32_B 1' client.exe c0 b1
is 'two ways of the same length' \
	"$(./uochain "$tmp/disc" "$tmp/ways/b" "$tmp/ways/a" |
		sed 's/ .*//')" '1.0.1
1.0.0'

# Mistakes in the files with the numbers.
mkdir "$tmp/pat"
fails 1 "uochain: no .pat files in $tmp/pat" ./uochain "$tmp/disc" "$tmp/pat"
fails 1 "uochain: cannot read $tmp/none: No such file or directory" \
	./uochain "$tmp/disc" "$tmp/none"
while IFS=: read -r text want; do
	printf %b "$text" >"$tmp/pat/a.pat"
	fails 1 "uochain: cannot read $tmp/pat/a.pat: $want" \
		./uochain "$tmp/disc" "$tmp/pat"
done <<'EOF'
:it is empty
Win32_UO_Gold:a line is not a name and a number
Win32_UO_Gold x:a line is not a name and a number
Win32_UO_Gold 1x:a line is not a name and a number
Win32_UO_Gold -1:a line is not a name and a number
Win32_\033[1mGold 1:a line is not a name and a number
Win32_UO_Gold 1 2:a line is not a name and a number
Win32_UO_Gold 2147483648:a line is not a name and a number
Win32_UO_Gold 1\n2\n:a line is not a name and a number
Win32_a_name_with_a_length_of_sixty_four_characters_or_even_more 1:File name too long
EOF
verinfo 'Win32_UO_Gold'
fails 1 "uochain: $tmp/disc/Verinfo: a line is not a name and a number" \
	./uochain "$tmp/disc" "${trees[@]}"

# Every client from The Second Age up to 4.0.11f. clients.sha1 has the sums of
# the clients in github.com/draxinar/uoclients.
mkdir "$tmp/t2a"
cp ../testdata/client/client_1.25.35.exe "$tmp/t2a/client.exe"
prints '' ./uochain -c "$tmp/real" "$tmp/t2a" ../testdata/patches
(cd "$tmp/real" && sha1sum -- *.exe) | LC_ALL=C sort >"$tmp/sums"
is 'the clients up to 4.0.11f' "$(wc -l <"$tmp/sums")" 132
is 'the clients that differ' \
	"$(LC_ALL=C sort clients.sha1 | LC_ALL=C comm -23 "$tmp/sums" -)" ''

finish uochain
