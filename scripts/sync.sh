#!/bin/bash
#
# sync.sh: list what the server has changed in the code copied from it.
#
# usage: sync.sh ouodir
#
# A comment line such as
#
#	ouo b329347d wombat.c g_TokenVariants
#
# marks a copy of a function or table of the ouo project, checked against
# that commit. sync.sh prints how each of them differs on the main branch
# of ouodir, and exits 1 if one does.

set -euo pipefail
# shellcheck disable=SC2046
unset $(git rev-parse --local-env-vars)

if [ $# -ne 1 ]; then
	echo 'usage: sync.sh ouodir' >&2
	exit 2
fi
ouo=$(realpath -e -- "$1")
cd "$(dirname "$(readlink -f "$0")")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
git -C "$ouo" rev-parse --verify main >"$tmp/main"
if ! grep -Eho 'ouo [0-9a-f]{8} [a-z_]+\.[ch] \w+' ./*/*.[ch] |
	cut -d' ' -f2- | sort -u >"$tmp/copies"; then
	echo 'sync.sh: no comment names a copy' >&2
	exit 1
fi

# definition commit file name: print a function or table of the server.
definition() {
	git -C "$ouo" show "$1:$2" | awk -v name="$3" '
		index($0, name "(") == 1 { print type; on = 1 }
		/^[a-z].* = {$/ && index($0, name "[") { on = 1 }
		on { print }
		/^}/ { on = 0 }
		{ type = $0 }'
}

status=0
while read -r commit file name; do
	definition "$commit" "$file" "$name" >"$tmp/old" || status=1
	definition main "$file" "$name" >"$tmp/new" || status=1
	if [ ! -s "$tmp/old" ]; then
		echo "sync.sh: $file at $commit defines no $name" >&2
		status=1
	fi
	diff -u --label "$file $name $commit" --label "$file $name main" \
		"$tmp/old" "$tmp/new" || status=1
done <"$tmp/copies"
exit "$status"
