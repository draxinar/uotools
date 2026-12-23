#!/bin/bash
#
# dynmigrate-test.sh: test dynmigrate.sh.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/files.sh
. ../scripts/files.sh
make -s -C ../dynconv || exit 1

usage='usage: dynmigrate.sh [-l] -S savedir [-o dir] [rundir]
       dynmigrate.sh -w world -S savedir [-o dir]'
fails 2 "$usage" ./dynmigrate.sh
fails 2 "$usage" ./dynmigrate.sh a
fails 2 "$usage" ./dynmigrate.sh -S a b c
fails 2 "$usage" ./dynmigrate.sh -w a
fails 2 "$usage" ./dynmigrate.sh -l -w a -S b
fails 2 "$usage" ./dynmigrate.sh -w a -S b c
fails 2 "./dynmigrate.sh: illegal option -- x"$'\n'"$usage" \
	./dynmigrate.sh -x -S a

# save dir total block: write a save with one block, in which a player has a
# pack and a pet. A barrel and a wild horse stand beside them.
save() {
	mkdir "$1"
	../dynconv/dynconv -e /dev/stdin "$1/"{dynidx0,dynamic0}.mul <<END
total $2
block $3
@=P
id=100
acct=1
name=Ada
loc=3329 2305 0
@=C
id=1073741925
type=3701
cont=100
@=D
id=1073741926
type=3821
cont=1073741925
@=N
id=103
loc=3330 2305 0
wom_var=obj myBoss 100
@=N
id=104
loc=3331 2305 0
@=D
id=1073741929
type=3703
loc=3332 2305 0
end

end
END
}
save "$tmp/full" 393216 213280
prints '' ./dynmigrate.sh -S "$tmp/full" -o "$tmp/new"
../dynconv/dynconv -d "$tmp/new/"{dynidx0,dynamic0}.mul "$tmp/new.txt"
is players "$(lines <"$tmp/new.txt" |
	grep -E 'loc=33(29|3[0-2]) 2305 0|cont=(1|1073741826)$')" \
	'@=P id=1 acct=1 name=Ada loc=3329 2305 0
@=C id=1073741826 type=3701 cont=1
@=D id=1073741827 type=3821 cont=1073741826
@=N id=4 loc=3330 2305 0 wom_var=obj myBoss 1'
is numbers "$(grep '^id=' "$tmp/new.txt" | sort | uniq -d)" ''

# Without the players, it is the world of dynfill.sh.
./dynfill.sh -o "$tmp/world"
../dynconv/dynconv -d "$tmp/world/"{dynidx0,dynamic0}.mul "$tmp/world.txt"
# rest file: a world but for its people and animals, with new numbers.
rest() {
	../dynutil/dynstrip -e PN "$1" | ../dynutil/dynmerge /dev/stdin
}
same world <(rest "$tmp/new.txt") <(rest "$tmp/world.txt")
./dynfill.sh -l -o "$tmp/world"
./dynmigrate.sh -l -S "$tmp/full" -o "$tmp/late"
for dir in world late; do
	../dynconv/dynconv -d "$tmp/$dir/"{dynidx0,dynamic0}.mul "$tmp/$dir.txt"
done
same 'world with -l' <(rest "$tmp/late.txt") <(rest "$tmp/world.txt")

# With -w, the script needs only itself, the tools and the world.
mkdir "$tmp/host"
(cd .. && cp --parents dynconv/dynconv dynutil/{dynmerge,dynremap,dynstrip} \
	dynfill/dynmigrate.sh "$tmp/host")
rm "$tmp/world.txt" "$tmp/late.txt"
(cd "$tmp" && host/dynfill/dynmigrate.sh -w world -S full -o later)
same 'world of -w' "$tmp/later" "$tmp/late"

# The bounties lie where their master stands, and all of them stay.
mkdir "$tmp/bounty"
../dynconv/dynconv -e /dev/stdin "$tmp/bounty/"{dynidx0,dynamic0}.mul <<'END'
total 393216
block 0
@=D
id=1073741825
type=1
loc=0 0 0
wom_scr=bountyinfo 1 obj subject 100
end

block 213280
@=P
id=100
acct=1
name=Ada
loc=3329 2305 0
end

end
END
./dynmigrate.sh -S "$tmp/bounty" -o "$tmp/world"
../dynconv/dynconv -d "$tmp/world/"{dynidx0,dynamic0}.mul "$tmp/world.txt"
is bounties "$(grep -aE '^wom_scr=bounty(info|master)' "$tmp/world.txt")" \
	'wom_scr=bountyinfo 1 obj subject 2
wom_scr=bountymasterboard 0'

# The save of a server with the demo's map has the same objects in other blocks.
# This is a copy, which has to build its programs.
save "$tmp/-demo" 6144 0
copy=$tmp/copy
mkdir "$copy"
cp -Rp ../{dynconv,dynfill,dynutil,lib,scripts,uopatch} "$copy"
ln -s "$PWD/../testdata" "$copy/testdata"
make -s -C "$copy/dynconv" clean
make -s -C "$copy/dynutil" clean
ln -s "$copy/dynfill/dynmigrate.sh" "$tmp/link"
ln -s link "$tmp/migrate"
rundir=$PWD/../testdata/rundir
(cd "$tmp" && CDPATH=. ./migrate -S -demo -- "$rundir") >"$tmp/out.txt" 2>&1
is 'status of the demo' "$? $(cat "$tmp/out.txt")" '0 '
same demo "$tmp/out" "$tmp/new"

# What is wrong with a directory shows before the work starts.
: >"$tmp/file"
mkdir "$tmp/empty"
fails 1 "$(mkdir -p "$tmp/file" 2>&1)" \
	./dynmigrate.sh -S "$tmp/empty" -o "$tmp/file" "$tmp/empty"
none=$(realpath -e "$tmp/none" 2>&1)
fails 1 "$none" ./dynmigrate.sh -S "$tmp/none" -o "$tmp/no"
fails 1 "$none" ./dynmigrate.sh -w "$tmp/none" -S "$tmp/full" -o "$tmp/no"
fails 1 'realpath: -: No such file or directory' \
	./dynmigrate.sh -S - -o "$tmp/no"
fails 1 "$none" ./dynmigrate.sh -S "$tmp/full" -o "$tmp/no" "$tmp/none"
is 'what it leaves then' "$(find "$tmp" -name no)" ''
fails 1 "dynconv: cannot open $tmp/empty/dynidx0.mul: $(
	)No such file or directory" \
	./dynmigrate.sh -S "$tmp/empty" -o "$tmp/no" "$tmp/empty"
fails 1 "decofill: cannot open $tmp/empty/tiledata.mul: $(
	)No such file or directory" \
	./dynmigrate.sh -S "$tmp/full" -o "$tmp/no" "$tmp/empty"

# A script that gets a signal waits for its last command and leaves nothing.
mkdir "$tmp/t"
TMPDIR=$tmp/t ./dynmigrate.sh -S "$tmp/full" -o "$tmp/no" &
while kill -0 $! && ! compgen -G "$tmp/t/*/demo.txt"; do
	sleep 0.1
done >/dev/null
is 'a signal to the script' "$(kill $! 2>&1)" ''
wait $!
is 'after a signal' "$? $(ls "$tmp/t")" '1 '

finish dynmigrate.sh
