#!/bin/bash
#
# testdata.sh: fetch sets of test data into testdata/ and keep them there.
#
# usage: testdata.sh set ...
#
# A set is some files of a GitHub repository at a fixed commit, so every
# run tests the same bytes. A set that is already there from the same source
# is kept.

set -euo pipefail

if [ $# -eq 0 ]; then
	echo 'usage: testdata.sh set ...' >&2
	exit 2
fi

cd "$(dirname "$(readlink -f "$0")")/.."
mkdir -p testdata

# Runs take turns, so that none fetches what another one is about to have. The
# programs that a run starts, below, have no part in its lock: one that goes on
# after its run was stopped would keep the others waiting.
exec 9<testdata
flock 9

tmp=testdata/tmp
trap 'rm -rf -- "$tmp"' EXIT

# needs program ...: stop if one of the programs is missing.
needs() {
	local program

	for program; do
		if ! command -v "$program" >/dev/null; then
			echo "testdata.sh: this set needs $program" >&2
			exit 1
		fi
	done
}

# have set source ...: tell whether testdata/set is there from that source.
have() {
	[ "$(cat "testdata/$1/.stamp" 2>/dev/null)" = "${*:2}" ]
}

# fetching url: make $tmp an empty directory for what comes from url.
fetching() {
	echo "testdata.sh: fetching $1" >&2
	rm -rf -- "$tmp"
	mkdir -p "$tmp"
}

# keep set source ...: move $tmp/set to testdata/set.
keep() {
	echo "${*:2}" >"$tmp/$1/.stamp"
	if [ -e "testdata/$1" ]; then
		mv -- "testdata/$1" "$tmp/old"
	fi
	mv -- "$tmp/$1" testdata
}

# github set repository commit path ...: check the paths of a repository
# at commit out into testdata/set.
github() {
	local new=$tmp/$1 url=https://github.com/$2 commit=$3 source=("$@")

	if have "$@"; then
		return
	fi
	shift 3
	needs git
	fetching "$url"
	# in a hook, git has the names of another repository in variables
	# shellcheck disable=SC2046
	unset $(git rev-parse --local-env-vars)
	# git asks for a password if the repository is gone, and would wait
	export GIT_ASKPASS='' GIT_TERMINAL_PROMPT=0
	git init -q --object-format=sha1 "$new"
	git -C "$new" config core.autocrlf false
	git -C "$new" config maintenance.auto false
	git -C "$new" remote add origin "$url"
	git -C "$new" sparse-checkout set --no-cone "$@"
	git -C "$new" fetch -q --depth 1 --filter=blob:none origin "$commit"
	git -C "$new" checkout -q FETCH_HEAD
	rm -rf -- "$new/.git"
	keep "${source[@]}"
}

for set; do
	case "$set" in
	# the scripts of the 1998 demo server, compiled and decoded
	scripts)
		github scripts draxinar/uodemo \
			77ca798a101a0eaa00ffe6703cae0a32a35907d3 \
			/rundir/scripts/ /rundir/scripts.wombat/
		;;
	*)
		echo "testdata.sh: $set: no such set" >&2
		exit 2
		;;
	esac
done 9<&-
