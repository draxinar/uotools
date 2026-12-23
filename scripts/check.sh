# shellcheck shell=bash
# check.sh: the checks that every test suite uses.
#
# A suite sources this file, calls is, same, prints and fails, and ends
# with finish. It prints one line when every check holds,
#
#	ok wombat 12 checks
#
# and otherwise each failed check with what it got and what it wanted,
# then a count, and exits 1. $tmp is a directory that goes at the end, after
# the jobs that are left in the background. A command that reads standard input
# finds it empty, so that it cannot wait for the terminal.

set -uo pipefail
export LC_ALL=C.UTF-8
exec </dev/null

checks=0
failed=0
tmp=$(mktemp -d) || exit 1
trap 'kill $(jobs -p) 2>/dev/null; wait; rm -rf -- "$tmp"' EXIT
trap 'exit 1' HUP INT TERM

# is name got want: check that two strings are the same.
is() {
	checks=$((checks + 1))
	if [ "$2" != "$3" ]; then
		failed=$((failed + 1))
		printf 'FAIL: %s\n\tgot  %s\n\twant %s\n' "$1" "${2@Q}" "${3@Q}"
	fi
}

# same name got want: check that two files or directories are the same.
same() {
	checks=$((checks + 1))
	if ! diff -r "$3" "$2" >"$tmp/diff" 2>&1; then
		failed=$((failed + 1))
		printf 'FAIL: %s\n' "$1"
		head -n 20 "$tmp/diff"
	fi
}

# also name file: print what another stream has got, with its name.
also() {
	if [ -s "$2" ]; then
		printf '\n%s: ' "$1"
		cat "$2"
	fi
}

# prints want command ...: check that a command succeeds, prints want, and
# leaves standard error empty.
prints() {
	local want=$1 got status=0

	shift
	got=$("$@" 2>"$tmp/stderr") || status=$?
	is "$*" "status $status: $got$(also 'standard error' "$tmp/stderr")" \
		"status 0: $want"
}

# fails status want command ...: check that a command exits with status,
# prints want on standard error, and leaves standard output empty.
fails() {
	local code=$1 want=$2 got status=0

	shift 2
	got=$("$@" 2>&1 >"$tmp/stdout") || status=$?
	is "$*" "status $status: $got$(also 'standard output' "$tmp/stdout")" \
		"status $code: $want"
}

# limited blocks command ...: run a command that can write files of so many
# blocks of 1,024 bytes.
limited() {
	(trap '' XFSZ && ulimit -f "$1" && shift && "$@")
}

# full command ...: run a command whose standard output is a full disk.
full() {
	"$@" >/dev/full
}

# mute command ...: run a command whose standard output goes nowhere.
mute() {
	"$@" >/dev/null
}

# le32 number ...: write numbers of four bytes, the low one first.
le32() {
	local n x

	for n; do
		printf -v x %08x $((n & 0xFFFFFFFF))
		printf %b "\x${x:6:2}\x${x:4:2}\x${x:2:2}\x${x:0:2}"
	done
}

# finish suite: print the result.
finish() {
	if [ "$failed" -gt 0 ]; then
		echo "FAIL $1: $failed of $checks checks"
		exit 1
	fi
	echo "ok $1 $checks checks"
}
