# shellcheck shell=bash
# cases.sh: what the test suites share, and small patches for uortp-test.sh
# and for dlltest.sh to try on the original DLL.

# shellcheck source=scripts/check.sh
. ../scripts/check.sh

# file path contents [date]: write a file, and date it in UTC.
file() {
	mkdir -p "$(dirname "$1")"
	printf %b "$2" >"$1"
	TZ=UTC touch -d "${3-2001-02-03 04:05:06}" "$1"
}

# dated path: print the date of a file in UTC.
dated() {
	TZ=UTC date -r "$1" '+%Y-%m-%d %H:%M:%S'
}

# tree dir: print the name and the contents of every file in dir.
tree() {
	(cd "$1" && find . -type f -printf '%P=' -exec cat {} \; -printf '\n' |
		LC_ALL=C sort)
}

# sparse dir file.rtp: apply a patch to a directory that lacks files, and pass
# over what uortp says about those.
sparse() {
	./uortp -xv -d "$1" "$2" 2>&1 | grep -v ': the file is missing$'
}

# outcomes dir: apply each patch in dir to an empty directory, and count what
# becomes of the entries.
outcomes() {
	local empty f

	empty=$(mktemp -d "$tmp/XXXXXX")/empty
	for f in "$1"/*.rtp; do
		mkdir "$empty"
		sparse "$empty" "$f"
		rm -r "$empty"
	done | sed 's/.*\[//' | sort | uniq -c | sed 's/^ *//'
}

# sample [-l]: make $tmp/sample.rtp, a patch that changes, adds and deletes
# files, two of them in folders, and $tmp/sample, a directory that it fits.
# mkrtp gets the option.
sample() {
	file "$tmp/hello" 'hello world' '1998-10-06 17:21:34'
	file "$tmp/there" 'hello there, world' '1999-02-28 23:59:59'
	file "$tmp/empty" ''
	file "$tmp/a" a
	file "$tmp/b" b
	./mkrtp "$@" Client.exe "$tmp/hello" "$tmp/there" \
		Art.mul "$tmp/a" "$tmp/b" Music/Digital/New.mp3 - "$tmp/a" \
		Help/Index.htm - "$tmp/b" \
		Body.def - "$tmp/empty" Chat.enu - "$tmp/a" \
		Cliloc.kor "$tmp/a" - Options.kor "$tmp/a" - >"$tmp/sample.rtp"
	rm -rf -- "$tmp/sample"
	file "$tmp/sample/CLIENT.EXE" 'hello world'
	file "$tmp/sample/art.mul" b
	file "$tmp/sample/MUSIC/old.mp3" b
	file "$tmp/sample/chat.enu" b
	file "$tmp/sample/cliloc.kor" a
	file "$tmp/sample/options.kor" b
}

# nosteps: print $tmp/sample.rtp, made without -l, with no steps for a progress
# bar in its header.
nosteps() {
	head -c 24 "$tmp/sample.rtp" && printf '\0\0' &&
		tail -c +31 "$tmp/sample.rtp"
}

# patch name numbers file old new ...: make $tmp/name.rtp, and its .pat file
# with the numbers. The contents of a file are the name of its version.
patch() {
	local path=$tmp/$1 pat=$2 args=() v

	shift 2
	while [ $# -gt 0 ]; do
		args+=("$1")
		for v in "$2" "$3"; do
			if [ "$v" != - ]; then
				file "$tmp/v/$v" "$v"
				v=$tmp/v/$v
			fi
			args+=("$v")
		done
		shift 3
	done
	mkdir -p "$(dirname "$path")"
	./mkrtp "${args[@]}" >"$path.rtp"
	printf %b "$pat" >"$path.pat"
}

# disc: make $tmp/disc, a client that the patches start from.
disc() {
	rm -rf -- "$tmp/disc"
	file "$tmp/disc/CLIENT.EXE" c0
	file "$tmp/disc/art.mul" a0
	file "$tmp/disc/login.cfg" l0
	verinfo 'Win32_UO_Shared 0\r\nWin32_UO_Gold 0\r\n\r\n'
}

# verinfo numbers: write the numbers of $tmp/disc.
verinfo() {
	printf %b "$1" >"$tmp/disc/Verinfo"
}

# files dir: print the files in dir, except for its verinfo files.
files() {
	tree "$1" | grep -aiv '^\(.*/\)\?verinfo=\|^Win32_\|^.\?$'
}

# num number ...: write numbers as in proto.h.
num() {
	local n x

	for n; do
		printf -v x %08x "$n"
		printf %b "\x${x:0:2}\x${x:2:2}\x${x:4:2}\x${x:6:2}"
	done
}

# str text ...: write strings.
str() {
	local s

	for s; do
		num ${#s}
		printf %s "$s"
	done
}

# cases command: make a patch of each case below, and run the command with the
# case's kind and name. $tmp/case.rtp is the patch of the file in $tmp/case,
# and $tmp/new is what the file should become.
#
# A case is
#
#	kind:name:old file:data:new file
#
# The data of diff is instructions. That of raw and coded is packed, for bytes
# without and with codes, and that of window for copies that reach back 4 KB.
# After ! the data is damaged, and the new file is what it would make if nobody
# saw the mistake.
cases() {
	local kind name old data new opts from

	while IFS=: read -r kind name old data new; do
		[ -n "$kind" ] || continue
		rm -rf -- "$tmp/case"
		mkdir "$tmp/case"
		file "$tmp/new" "$new"
		from=-
		opts=(-b "$data")
		case $kind in
		*coded) opts+=(-c) ;;
		*window) opts+=(-w) ;;
		*diff)
			opts=(-i "$data")
			from=$tmp/case/file
			file "$from" "$old"
			;;
		esac
		./mkrtp "${opts[@]}" file "$from" "$tmp/new" >"$tmp/case.rtp"
		"$1" "$kind" "$name"
	done <<'END'
diff:end:x:02 00 01:
diff:copy:abcdef:02 00 03 01 03 01:bcd
diff:copy of nothing from the end:abc:02 00 03 00 02 03 03 00 01:ab
diff:gap and copy:abcd:02 00 04 01 02 02 05 2d 01:-cd
diff:three gaps:abc:02 00 04 01 00 01 04 01 01 01 04 01 02 01 05 31 32 33 34 01:1a2b3c4
diff:no gap to fill:abc:02 00 03 00 02 05 01:ab
diff:gap to fill twice:abc:02 00 04 01 00 02 05 2d 05 01:-ab
diff:number of 13 bits:abc:02 00 03 40 01 40 02 01:bc
diff:number of 20 bits:abc:02 00 03 60 01 00 60 02 00 01:bc
diff:number of 27 bits:abc:02 00 03 70 01 00 00 70 02 00 00 01:bc
diff:number of 32 bits:abc:02 00 03 78 01 00 00 00 78 02 00 00 00 01:bc
diff:add to a byte:abcd:02 00 03 00 04 06 01 ff 06 02 02 01:aacf
diff:add to a byte before:abcd:02 00 03 00 04 06 03 01 06 82 01 01:acce
diff:add to bytes:abcd:02 00 03 00 04 07 ff 02 00 02 01:`bbd
diff:add to bytes, 14:abcd:02 00 03 00 04 0e 01 02 01 02 01:acce
diff:add from the start again:abcd:02 00 03 00 04 06 01 01 07 01 01 01 0d 01 01 01 01:aecd
diff:add after several:abcd:02 00 03 00 04 07 01 01 01 06 01 01 01:acdd
diff:add to each byte:abcd:02 00 03 00 04 0d 02 00 01 02 ff 01:bbbd
diff:add to a word:abcd:02 00 03 00 04 0f ff 00 01 00 01:`ccd
diff:add to a word without the last carry:ab:02 00 03 00 02 0f ff ff 01 00 01:`b
diff:add to a double word:abcd:02 00 03 00 04 10 01 00 00 01 01 00 01:bbce
diff:remembered copies:abcd:02 00 08 01 02 08 00 01 09 01 09 00 09 01 01:abca
diff:gap and remembered copy:abcd:02 00 08 00 02 0a 01 00 05 2d 01:-ab
diff:zeros:x:02 00 0b 02 07 41 02 00 01 01:AA
diff:gap and zeros:x:02 00 0c 01 01 06 01 42 05 41 01:AB
diff:fill with a byte:x:02 00 11 78 03 01:xxx
diff:fill with a word:x:02 00 12 78 79 05 01:xyxyx
diff:fill with a double word:x:02 00 13 61 62 63 64 06 01:abcdab
diff:fill and zeros:x:02 00 11 78 02 0b 02 01:xx\0\0
diff:gap and fill with a byte:x:02 00 14 01 78 02 05 2d 01:-xx
diff:gap and fill with a word:x:02 00 15 01 78 79 03 05 2d 01:-xyx
diff:gap and fill with a double word:x:02 00 16 01 61 62 63 64 05 05 2d 01:-abcda
!diff:no end:abcd:02 00 03 00 03:abc
!diff:instruction 0:x:02 00 00 01:
!diff:instruction 23:x:02 00 17 01:
!diff:half a number:abc:02 00 03 40:\0\0\0
!diff:copy from past the old file:abc:02 00 03 02 03 01:\0\0\0
!diff:copy from far past the old file:abc:02 00 03 71 01 00 00 02 01:bc
!diff:copy from before the old file:abc:02 00 03 81 01 01:\0
!diff:copy too much:abcd:02 00 03 00 04 01:\0\0\0
!diff:gap too long:abcd:02 00 04 04 00 01 01:a\0\0
!diff:gap and copy too much:abcd:02 00 04 01 00 04 01:\0\0\0
!diff:gap without its bytes:abc:02 00 04 01 00 01 05:\0a
!diff:add past the end:abcd:02 00 03 00 03 06 03 01 01:abc
!diff:add to a double word at the end:abcd:02 00 03 00 03 10 01 00 00 00 01 02 01:abc
!diff:add before the start:abcd:02 00 03 00 03 06 81 01 01:abc
!diff:add without end:abcd:02 00 03 00 03 07 01 78 ff ff ff ff:abc
!diff:copy that was not remembered:abc:02 00 09 00 01:\0
!diff:too many zeros:x:02 00 0b 04 01:\0\0\0
!diff:fill too much:x:02 00 11 78 04 01:\0\0\0
raw:nothing::1 0000000 0 000000:
raw:bytes::0 01100001 0 01100010 1 0000000 0 000000:ab
raw:copy::0 01100001 0 01100010 1 0000001 0 000000 0 000010 1 0000000 1:abab
raw:copy from before the start::0 01100001 1 0000001 0 000000 0 000010 1 0000000 1:a\0a
window:copy::0 01100001 0 01100010 1 000001 0 000000 0 000010 1 000000 1:abab
coded:codes::0 0 01100001 0 1 0 0 01100010 0 01 0 1 01100011 1 0000000 0 000000:aabbc
coded:filler::0 1 1 0000000 0 000000:\01
!raw:no end::0 01100001:a\0
!raw:end too early::0 01100001 1 0000000 0 000000:a\0
!raw:end cut short::0 01100001 1 000000:a
!raw:bytes too many::0 01100001 0 01100010 0 01100011 0 01100100 1 0000000 0 000000:a
!raw:copy too long::0 01100001 0 01100001 0 01100001 1 0000111 0 000000 0 001000 1 0000000 1:aaa\0\0\0
!raw:copy of its own bytes::0 01100001 0 01100010 1 0000001 0 000000 0 000011 1 0000000 1:ababa
END
}
