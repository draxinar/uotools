#!/bin/bash
#
# test.sh: test decrypt.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/check.sh
. ../scripts/check.sh
../scripts/testdata.sh ciphers clients || exit 1

# client version: name the file of a client.
client() {
	ls ../testdata/{ciphers,clients}/*[_.]"$1".exe 2>/dev/null
}

# changes old new: print where two files differ, with the new bytes.
changes() {
	local at new next=-1

	while read -r at _ new; do
		if [ "$at" -ne "$next" ]; then
			printf '\n0x%08X' $((at - 1))
		fi
		printf ' %02X' $((8#$new))
		next=$((at + 1))
	done < <(cmp -l "$1" "$2")
}

# decrypts version loads changes: check what decrypt finds in a client, and
# what it changes.
decrypts() {
	local exe

	exe=$(client "$1")
	prints "$2" ./decrypt "$exe"
	prints '' ./decrypt "$exe" "$tmp/new"
	is "size of $1" "$(stat -c %s "$tmp/new")" "$(stat -c %s "$exe")"
	is "changes of $1" "$(changes "$exe" "$tmp/new")" $'\n'"$3"
	fails 1 "decrypt: cannot decrypt $tmp/new: it has no login cipher" \
		./decrypt "$tmp/new"
}

usage='usage: decrypt client.exe [out.exe]'
fails 2 "$usage" ./decrypt
fails 2 "$usage" ./decrypt a b c
fails 2 "./decrypt: invalid option -- 'x'"$'\n'"$usage" ./decrypt -x

decrypts 1.23 $'0x00097903\tlogin
0x00097F3A\tlogin' '0x00097903 BA 00 00 00
0x00097908 90 90
0x00097F3A 90 90 90 90 90 90'
decrypts 1.25.0 $'0x000693EE\tlogin
0x000698E0\tlogin' '0x000693EE B1 00 90 90 90 90
0x000698E0 B2 00 90 90 90 90'
decrypts 1.25.32_nont2a $'0x0007609E\tlogin' '0x0007609E B1 00 90 90 90 90'
decrypts 1.25.35 $'0x00088A4E\tlogin' '0x00088A4E B1 00 90 90 90 90'
decrypts 1.26.0 $'0x000AF645\tlogin
0x0000CFD9\tBlowfish' '0x0000CFD9 B1 00 90
0x000AF645 B0 00 90 90 90 90'
decrypts 2.0.0c $'0x000BCD0C\tlogin
0x0000F8E9\tBlowfish
0x000C458E\tTwofish
0x000C45D3\tTwofish' '0x0000F8E9 B1 00 90
0x000BCD0C B1 00 90 90 90 90
0x000C458E B0 00 90 90 90 90 90
0x000C45D3 B0 00 90'
decrypts 2.0.8 $'0x0002CDDB\tlogin
0x000D876E\tTwofish
0x000D87B3\tTwofish
0x0002D772\tMD5' '0x0002CDDB B2 00 90 90 90 90
0x0002D772 B2 00 90 90 90 90 90
0x000D876E B0 00 90 90 90 90 90
0x000D87B3 B0 00 90'
decrypts 7.0.24.2 $'0x000634B0\tlogin
0x00084035\tTwofish
0x00084080\tTwofish
0x00064C23\tMD5' '0x000634B0 B0 00 90 90 90 90
0x00064C23 B2 00 90 90 90 90 90
0x00084035 B1 00 90 90 90 90 90
0x00084080 B1 00 90'
decrypts 7.0.118.46 $'0x00066CC0\tlogin
0x0008CBA5\tTwofish
0x0008CBF0\tTwofish
0x00068453\tMD5' '0x00066CC0 B0 00 90 90 90 90
0x00068453 B2 00 90 90 90 90 90
0x0008CBA5 B1 00 90 90 90 90 90
0x0008CBF0 B1 00 90'
# Kingdom Reborn
decrypts 2-45-3-13 $'0x00115068\tlogin
0x00112CEA\tAES' '0x00112CEA 83 C4 08 90 90
0x00115068 B1 00 90'
decrypts 2-57-0-17 $'0x001DD4B7\tlogin
0x001DA0ED\tAES' '0x001DA0ED 83 C4 08
0x001DD4B7 B1 00 90'
# the Enhanced Client
decrypts 4.0.118.50 $'0x00241037\tlogin
0x0023E852\tTwofish
0x00240727\tMD5
0x0023D97D\tAES' '0x0023D97D 83 C4 08
0x0023E852 B0 00 90 90 90 90 90
0x00240727 B2 00 90 90
0x00241037 B1 00 90'

# refuses file why: check that decrypt says why it leaves a file alone.
refuses() {
	fails 1 "decrypt: cannot decrypt $1: it has $2" ./decrypt "$1" "$tmp/no"
	is "file from $1" "$(compgen -G "$tmp/no*")" ''
}

# spoil version offset ...: put a client with a zero at each offset into
# $tmp/bad.
spoil() {
	local at

	cp -f "$(client "$1")" "$tmp/bad"
	shift
	for at; do
		printf '\0' | dd of="$tmp/bad" bs=1 seek=$((at)) \
			conv=notrunc status=none
	done
}

# The client of Third Dawn has the ciphers of 2.0.8 but for one load.
cp -f "$(client 2.0.8)" "$tmp/bad"
printf '\x8A\x83\x4C\x11\0\0\x83\xC4\x14\xC7\x83\x4C\x12\0\0\1\0\0\0' |
    dd of="$tmp/bad" bs=1 seek=$((0xD87B3)) conv=notrunc status=none
prints $'0x0002CDDB\tlogin
0x000D876E\tTwofish
0x000D87B3\tTwofish
0x0002D772\tMD5' ./decrypt "$tmp/bad"
prints '' ./decrypt "$tmp/bad" "$tmp/new"
is 'the load of Third Dawn' "$(changes "$tmp/bad" "$tmp/new" | tail -n 1)" \
	'0x000D87B3 B0 00 90 90 90 90'

refuses ../testdata/ciphers/godclient208n.exe 'no login cipher'
refuses /dev/null 'no login cipher'
printf '\x8Aabcdef' >"$tmp/bad"
refuses "$tmp/bad" 'no login cipher'

# The first zero spoils the mask of the login key, the second the load of the
# login cipher, and the others a load of a cipher in the game.
spoil 2.0.8 0x2CF67
refuses "$tmp/bad" 'no login cipher'
spoil 2.0.8 0x2CDDB
refuses "$tmp/bad" 'no login cipher'
for at in 0xD876E 0xD87B3 0x2D772; do
	spoil 2.0.8 $at
	refuses "$tmp/bad" 'an unknown cipher'
done
# Without its loads, only the table of a cipher tells that it is there.
spoil 1.26.0 0xCFD9
refuses "$tmp/bad" 'an unknown cipher'
spoil 7.0.24.2 0x84035 0x84080 0x64C23
refuses "$tmp/bad" 'an unknown cipher'

# A load that is there twice could be either one.
cp -f "$(client 2.0.8)" "$tmp/bad"
dd if="$(client 2.0.8)" bs=1 skip=$((0xD876E)) count=14 status=none >>"$tmp/bad"
refuses "$tmp/bad" 'an unknown cipher'

# A file can end within the code of the login key, or of a load.
for size in 0x2CF67 0x2CF89 0x2CF8B; do
	head -c $((size)) "$(client 2.0.8)" >"$tmp/bad"
	refuses "$tmp/bad" 'no login cipher'
done
for size in 0xD8772 0xD87C0; do
	head -c $((size)) "$(client 2.0.8)" >"$tmp/bad"
	refuses "$tmp/bad" 'an unknown cipher'
done

# The client itself stays.
cp -f "$(client 2.0.8)" "$tmp/old.exe"
ln -s old.exe "$tmp/link.exe"
fails 1 "decrypt: $tmp/old.exe and $tmp/link.exe are the same file" \
	./decrypt "$tmp/old.exe" "$tmp/link.exe"
same 'the client' "$tmp/old.exe" "$(client 2.0.8)"

fails 1 "decrypt: cannot open $tmp/none: No such file or directory" \
	./decrypt "$tmp/none"
fails 1 "decrypt: cannot create $tmp/none/new: No such file or directory" \
	./decrypt "$(client 2.0.8)" "$tmp/none/new"
fails 1 "decrypt: cannot write $tmp/new: File too large" \
	limited 1024 ./decrypt "$(client 2.0.8)" "$tmp/new"
fails 1 'decrypt: cannot write /dev/full: No space left on device' \
	./decrypt "$(client 1.25.35)" /dev/full
fails 1 'decrypt: cannot write standard output: No space left on device' \
	full ./decrypt "$(client 1.25.35)"

finish decrypt
