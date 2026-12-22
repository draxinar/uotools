#!/bin/bash
#
# convert.sh: run wombat on each script of a directory.
#
#	convert.sh -d|-f [-s sdb.txt] srcdir dstdir
#	convert.sh -c [-r refdir] [-s sdb.txt] srcdir dstdir
#
# With -r, the file of the same name in refdir is the reference of a script,
# if there is one. Without -s, sdb.txt is the one in refdir or else in srcdir.

set -uo pipefail
shopt -s nullglob
export LC_ALL=C

usage() {
	echo >&2 'usage: convert.sh -d|-f [-s sdb.txt] srcdir dstdir'
	echo >&2 '       convert.sh -c [-r refdir] [-s sdb.txt] srcdir dstdir'
	exit 2
}

mode=
refdir=
sdb=
while getopts cdfr:s: c; do
	case $c in
	c | d | f)
		[ -z "$mode" ] || usage
		mode=$c
		;;
	r) refdir=$OPTARG ;;
	s) sdb=$OPTARG ;;
	*) usage ;;
	esac
done
shift $((OPTIND - 1))
[ -n "$mode" ] && [ $# -eq 2 ] || usage
[ -z "$refdir" ] || [ "$mode" = c ] || usage
srcdir=$1
dstdir=$2
wombat=$(dirname "$(readlink -f "$0")")/wombat

if [ -n "$refdir" ] && [ ! -d "$refdir" ]; then
	echo "convert.sh: $refdir is no directory" >&2
	exit 1
fi
scripts=("$srcdir"/*.m)
if [ ${#scripts[@]} -eq 0 ]; then
	echo "convert.sh: no scripts in $srcdir" >&2
	exit 1
fi
mkdir -p -- "$dstdir" || exit 1
failed=0
for f in "${scripts[@]}"; do
	name=${f##*/}
	ref=()
	[ -n "$refdir" ] && [ -e "$refdir/$name" ] && ref=(-r "$refdir/$name")
	"$wombat" "-$mode" "${ref[@]}" -s "${sdb:-${refdir:-$srcdir}/sdb.txt}" \
		-- "$f" "$dstdir/$name" || failed=$((failed + 1))
done
if [ "$failed" -gt 0 ]; then
	echo "convert.sh: $failed of ${#scripts[@]} scripts failed" >&2
	exit 1
fi
