#!/bin/bash
#
# cliloc-test.sh: test cliloc.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/files.sh
. ../scripts/files.sh
../scripts/testdata.sh cliloc oldcliloc || exit 1
make -s -C ../uopatch uortp || exit 1

usage='usage: cliloc file.enu'
fails 2 "$usage" ./cliloc
fails 2 "$usage" ./cliloc a b
fails 2 "./cliloc: invalid option -- 'x'"$'\n'"$usage" ./cliloc -x

# A later file has UTF-8.
cliloc '500000 one' '3000000 ' '7 été  de	pluie'
prints $'500000\tone\n3000000\t\n7\tété  de\tpluie' ./cliloc "$tmp/cliloc.enu"
cliloc
prints '' ./cliloc "$tmp/cliloc.enu"

# pack file: write a later file as clients from 7.0.104.0 on have it, which
# makes their Cliloc.chs from what is in it.
pack() {
	le32 $(($(stat -c %s "$1") ^ 0x8E2C9A3D))
	printf %b "$(od -An -v -tu1 "$1" | awk '
		# place tells where v is in a list, and moves it to the front.
		function place(list, v,		i, k) {
			for (k = 0; k in list && list[k] != v; k++)
				;
			for (i = k; i > 0; i--)
				list[i] = list[i - 1]
			list[0] = v
			return k
		}

		{
			for (i = 1; i <= NF; i++)
				places[$i, count[$i]++] = place(recent, $i)
		}

		END {
			for (v = 0; v < 256; v++) {
				initial[v] = v
				left[v] = count[v]
				for (i = 1; i < 2 ^ 32; i *= 256)
					packed[n++] = int(count[v] / i) % 256
			}
			for (;;) {
				most = 0
				for (v = 1; v < 256; v++) {
					if (left[v] > left[most])
						most = v
				}
				if (left[most] == 0)
					break
				for (i = 0; i < count[most]; i++)
					packed[n++] = places[most, i]
				left[most] = 0
			}
			for (i = 0; i < 15368; i++)
				packed[n++] = 0
			for (i = 0; i < n; i++)
				printf "\\0%03o", place(initial, packed[i])
		}')"
}

for messages in '500000 one;3000000 ;7 été  de	pluie' '1 aaaaaaaaaaaaaaaa' \
	''; do
	IFS=\; read -ra list <<<"$messages"
	cliloc "${list[@]}"
	pack "$tmp/cliloc.enu" >"$tmp/packed.enu"
	prints "$(./cliloc "$tmp/cliloc.enu")" ./cliloc "$tmp/packed.enu"
done

# chunk type data: write a chunk. Its data and what this writes have bytes that
# are not letters as escapes for printf %b.
chunk() {
	local n

	n=$(printf %b "$2" | wc -c)
	printf '%s\\0000\\0000\\0000\\0%03o%s' "$1" "$n" "$2"
	[ $((n % 2)) -eq 0 ] || printf '\\0000'
}

# texts file width data: write an earlier file, whose characters have width
# bytes, with the data of the texts.
texts() {
	local zeros='\0000\0000\0000\0000\0000\0000\0000'

	printf %b "$(chunk FORM "DATA$(chunk FORM "LANG$(
		chunk INFO "enu\\0000\\0$2${zeros}name\\0000")$(
		chunk TEXT "$3")")")" >"$tmp/$1"
}

# An earlier file has characters of 1 or 2 bytes, those of 1 byte from
# Windows-1252, and its name tells the numbers of its messages.
texts cliloc16.enu 1 'one\0000\0000\0351t\0351\0000'
prints $'1016000\tone\n1016001\t\n1016002\tété' ./cliloc "$tmp/cliloc16.enu"
# Windows-1252 leaves out 5 of the values from 128 on, which stay the same.
bytes=
for n in {128..255}; do
	case $n in
	129 | 141 | 143 | 144 | 157) ;;
	*) printf -v bytes '%s\\0%o' "$bytes" "$n" ;;
	esac
done
texts cliloc17.enu 1 "$bytes\\0000I\\0222m\\0000$(
	)\\0201\\0215\\0217\\0220\\0235\\0000"
want=$(printf %b "$bytes" | iconv -f WINDOWS-1252 -t UTF-8)
prints $'1017000\t'"$want"$'\n1017001\tI\u2019m
1017002\t\u81\u8d\u8f\u90\u9d' ./cliloc "$tmp/cliloc17.enu"
texts INTLOC02.JPN 2 'A\0000\0177\0000\0200\0000\0377\0007\0000\0010'$(
	)'\0163\0376\0000\0000\0351\0000\0000\0000'
prints $'3002000\tA\u7f\u80\u7ff\u800\ufe73\n3002001\té' \
	./cliloc "$tmp/INTLOC02.JPN"
texts cliloc06.kor 2 '\0377\0327\0000\0330\0377\0337\0000\0340\0000\0000'
prints $'1006000\t\ud7ff\ufffd\ufffd\ue000' ./cliloc "$tmp/cliloc06.kor"
texts CLILOC-1.ENU 1 'one\0000'
prints $'500000\tone' ./cliloc "$tmp/CLILOC-1.ENU"
(cd "$tmp" && mkdir cliloc01.d && cp cliloc16.enu cliloc01.d/cliloc00.fra)
prints $'1000000\tone\n1000001\t\n1000002\tété' \
	./cliloc "$tmp/cliloc01.d/cliloc00.fra"
texts cliloc99.enu 1 ''
prints '' ./cliloc "$tmp/cliloc99.enu"

for name in cliloc.enu cliloc1.enu cliloc160.enu cliloc16enu cliloc-2.enu \
	other16.enu 16.enu; do
	cp "$tmp/cliloc16.enu" "$tmp/$name"
	fails 1 "cliloc: $tmp/$name: want a name such as cliloc16.enu" \
		./cliloc "$tmp/$name"
done

# cut file want n ...: check that cliloc stops at the first n bytes of a file.
cut() {
	local file=$1 path=$tmp/cut/$1 want=$2 n

	shift 2
	mkdir -p "$tmp/cut"
	for n; do
		head -c "$n" "$tmp/$file" >"$path"
		fails 1 "cliloc: $path: $want" ./cliloc "$path"
	done
}
cut cliloc16.enu 'want a cliloc file' 0 3 7
cut cliloc16.enu 'the file is cut off' 8 12 15 24 31 50 57 60 66
cliloc '1 one' '2 two'
cut cliloc.enu 'want a cliloc file' 0 3 5
cut cliloc.enu 'the file is cut off' 7 12 13 15 17 22 25
texts cliloc16.enu 1 'one\0000two'
fails 1 "cliloc: $tmp/cliloc16.enu: the last text is cut off" \
	./cliloc "$tmp/cliloc16.enu"
texts cliloc16.enu 2 'A\0000\0000\0000\0000'
fails 1 "cliloc: $tmp/cliloc16.enu: the last text is cut off" \
	./cliloc "$tmp/cliloc16.enu"
texts cliloc16.enu 3 'one\0000'
fails 1 "cliloc: $tmp/cliloc16.enu: want characters of 1 or 2 bytes" \
	./cliloc "$tmp/cliloc16.enu"
printf %b "$(chunk FORM "LANG$(chunk TEXT 'one\0000')")" >"$tmp/cliloc16.enu"
fails 1 "cliloc: $tmp/cliloc16.enu: want characters of 1 or 2 bytes" \
	./cliloc "$tmp/cliloc16.enu"
cliloc '1 one' '2 two'
pack "$tmp/cliloc.enu" >"$tmp/packed.enu"
cut packed.enu 'want a cliloc file' 0 4 5 1027
cut packed.enu 'the file is cut off' 1028 1053
# A byte at 4 tells how often a value occurs, and at 1028 where one starts.
while read -r at want; do
	cp "$tmp/packed.enu" "$tmp/bad.enu"
	printf '\0' | dd of="$tmp/bad.enu" bs=1 seek="$at" conv=notrunc \
		status=none
	fails 1 "cliloc: $tmp/bad.enu: $want" ./cliloc "$tmp/bad.enu"
done <<'END'
4 want a cliloc file
1028 the file is damaged
END
printf 'no cliloc' >"$tmp/cliloc.enu"
pack "$tmp/cliloc.enu" >"$tmp/other.enu"
fails 1 "cliloc: $tmp/other.enu: want a cliloc file" ./cliloc "$tmp/other.enu"
fails 1 "cliloc: cannot open $tmp/none: No such file or directory" \
	./cliloc "$tmp/none"
cliloc '1 one'
fails 1 'cliloc: cannot write standard output: No space left on device' \
	full ./cliloc "$tmp/cliloc.enu"

# Most messages kept their numbers and texts up to the later files.
for patch in oldcliloc/{1-26-4i,3-0-5e}.rtp cliloc/3-0-8z.rtp; do
	../uopatch/uortp -x -i -d "$tmp" "../testdata/$patch" >/dev/null 2>&1
done
while read -r file want; do
	./cliloc "$tmp/$file" | sort >"$tmp/old"
	./cliloc "$tmp/cliloc.${file#*.}" | sort >"$tmp/new"
	is "$file" "$(comm -12 "$tmp/old" "$tmp/new" | wc -l)" "$want"
done <<'END'
cliloc-1.deu 3364
cliloc02.fra 165
cliloc18.enu 364
cliloc42.enu 971
cliloc46.kor 474
intloc06.jpn 92
END

finish cliloc
