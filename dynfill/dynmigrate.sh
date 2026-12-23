#!/bin/bash
#
# dynmigrate.sh [-l] -S savedir [-o dir] [rundir]: make the world of dynfill.sh
# around the players of a save, with -l also what came after 1999. They keep
# what dynstrip -p says is theirs. The new save goes to dir, or else to out.
#
# dynmigrate.sh -w world -S savedir [-o dir]: take the world that dynfill.sh has
# put in the directory world, and the tools as they are. This runs on a machine
# that has only these.

set -euo pipefail

usage() {
	echo 'usage: dynmigrate.sh [-l] -S savedir [-o dir] [rundir]
       dynmigrate.sh -w world -S savedir [-o dir]' >&2
	exit 2
}

later=()
save=
world=
out=out
while getopts S:lo:w: c; do
	case $c in
	S) save=$OPTARG ;;
	l) later=(-l) ;;
	o) out=$OPTARG ;;
	w) world=$OPTARG ;;
	*) usage ;;
	esac
done
shift $((OPTIND - 1))
[ -n "$save" ] && [ $# -le 1 ] || usage
[ -z "$world" ] || [ $((${#later[@]} + $#)) -eq 0 ] || usage

save=$(realpath -e -- "$save")
if [ -n "$world" ]; then
	world=$(realpath -e -- "$world")
fi
if [ $# -eq 1 ]; then
	rundir=$(realpath -e -- "$1")
	set -- "$rundir"
fi
mkdir -p -- "$out"
out=$(realpath -e -- "$out")

cd "$(dirname "$(readlink -f "$0")")"
if [ -z "$world" ]; then
	# Runs take turns to build the tools.
	flock .. make -s -C ../dynconv
	flock .. make -s -C ../dynutil
fi

tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
trap 'exit 1' HUP INT TERM

../dynconv/dynconv -d "$save/"{dynidx0,dynamic0}.mul "$tmp/save.txt"
if [ "$(head -n 1 "$tmp/save.txt")" = 'total 6144' ]; then
	../dynutil/dynremap "$tmp/save.txt"
else
	cat "$tmp/save.txt"
fi | ../dynutil/dynstrip -p >"$tmp/players.txt"

if [ -z "$world" ]; then
	./dynfill.sh "${later[@]}" -o "$tmp" "$@"
	world=$tmp
fi
../dynconv/dynconv -d "$world/"{dynidx0,dynamic0}.mul "$tmp/world.txt"
../dynutil/dynmerge "$tmp/"{players,world}.txt >"$tmp/all.txt"
../dynconv/dynconv -e "$tmp/all.txt" "$out/"{dynidx0,dynamic0}.mul
