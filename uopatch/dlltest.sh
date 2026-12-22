#!/bin/bash
#
# dlltest.sh: check that uortp does what the original DLL does, with the
# patches in cases.sh, two real ones and those on the command line. The
# latter are applied to copies of dir, one after the other. It runs the DLL
# with wine and the rtpatch.exe that make test-dll builds.
#
# usage: dlltest.sh patchw32.dll [dir file.rtp ...]

if [ $# -eq 0 ]; then
	echo 'usage: dlltest.sh patchw32.dll [dir file.rtp ...]' >&2
	exit 2
fi
paths=()
for f; do
	paths+=("$(realpath -m "$f")")
done
unset CDPATH
cd "$(dirname "$0")" || exit 1
../scripts/testdata.sh client dll patches || exit 1
dll=${paths[0]}
dir=${paths[1]-}
# shellcheck source=uopatch/cases.sh
. ./cases.sh

# The DLL gets the time zone from the server of wine, so this uses its own one.
export TZ=UTC WINEPREFIX=$PWD/../testdata/wine
export WINEDEBUG=-all WINEDLLOVERRIDES=mscoree,mshtml=
unset DISPLAY WAYLAND_DISPLAY

# files dir: list the files in a directory with their dates and sizes, and the
# contents of those that changed since $tmp/mark. The permissions stay out, as
# only the DLL makes files read-only.
files() {
	(cd "$1" && find . -type f -printf '%p %Ts %s\n' &&
		find . -type f -cnewer "$tmp/mark" -exec sha1sum {} +) |
		LC_ALL=C sort
}

# both name file.rtp: apply a patch to $tmp/dll with the DLL and to $tmp/our
# with uortp, and check that both do the same.
both() {
	touch "$tmp/mark"
	if ! wine ./rtpatch.exe "$dll" "$2" "$tmp/dll" >"$tmp/said" 2>&1; then
		if grep -aq 'Need to update PATCH.EXE' "$tmp/said"; then
			echo "dlltest.sh: $1 is too new for this DLL"
			return
		fi
		is "$1: what the DLL says" \
			"$(tr -cd '[:print:]' <"$tmp/said")" ''
	fi
	is "$1: what uortp says" "$(./uortp -xT -d "$tmp/our" "$2" 2>&1)" ''
	files "$tmp/dll" >"$tmp/dll.files"
	files "$tmp/our" >"$tmp/our.files"
	same "$1" "$tmp/our.files" "$tmp/dll.files"
}

# start dir: make the two copies of a directory.
start() {
	rm -rf -- "$tmp/dll" "$tmp/our"
	cp -a "$1" "$tmp/dll"
	cp -a "$1" "$tmp/our"
}

# try kind name: apply the patch of a case, unless it is damaged.
try() {
	case $1 in
	!*) return ;;
	esac
	start "$tmp/case"
	both "$1: $2" "$tmp/case.rtp"
}
cases try

for opt in '' -l; do
	sample ${opt:+"$opt"}
	start "$tmp/sample"
	both "sample $opt" "$tmp/sample.rtp"
	both "sample $opt again" "$tmp/sample.rtp"
done
sample
nosteps >"$tmp/nosteps.rtp"
start "$tmp/sample"
both 'a patch without steps' "$tmp/nosteps.rtp"

mkdir "$tmp/client"
cp ../testdata/client/client_1.25.35.exe "$tmp/client/client.exe"
start "$tmp/client"
for v in 1-25-35g 4-0-11d; do
	both "$v" "../testdata/patches/$v.rtp"
done

if [ -n "$dir" ]; then
	start "$dir"
	for f in "${paths[@]:2}"; do
		both "${f##*/}" "$f"
	done
fi

finish dlltest
