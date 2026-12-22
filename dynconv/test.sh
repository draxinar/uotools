#!/bin/bash
#
# test.sh: test dynconv.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/check.sh
. ../scripts/check.sh
../scripts/testdata.sh demo world || exit 1

# decode index data: decode a save, whose index is numbers and whose data is
# for printf, and print the text.
decode() {
	# shellcheck disable=SC2086
	le32 $1 >"$tmp/idx"
	printf %b "$2" >"$tmp/dat"
	./dynconv -d "$tmp/idx" "$tmp/dat"
}

# encode text: encode a text, and print the numbers of the index and the data.
encode() {
	printf %b "$1" >"$tmp/in.txt"
	rm -f "$tmp/idx" "$tmp/dat"
	./dynconv -e "$tmp/in.txt" "$tmp/idx" "$tmp/dat" || return
	od --endian=little -An -v -w12 -td4 "$tmp/idx" |
		sed 's/  *//; s/  */ /g'
	tr '\0' '|' <"$tmp/dat"
}

usage='usage: dynconv -d dynidx.mul dynamic.mul [out.txt]
       dynconv -e in.txt dynidx.mul dynamic.mul'
fails 2 "$usage" ./dynconv
fails 2 "$usage" ./dynconv a b
fails 2 "$usage" ./dynconv -d a
fails 2 "$usage" ./dynconv -d a b c d
fails 2 "$usage" ./dynconv -e a b
fails 2 "$usage" ./dynconv -e a b c d
fails 2 "$usage" ./dynconv -d -e a b c
fails 2 "./dynconv: invalid option -- 'x'"$'\n'"$usage" ./dynconv -x

# Two objects and a block of only an end, with an empty block between them.
# The second string of the book goes on after two newlines.
idx='0 46 0 -1 -1 0 46 4 0'
dat='@=D\0id=7\0\0@=B\0id=8\0text=a\n\n\tb\r\0loc=1 2 3\0\0end\0end\0'
text='total 3
block 0
@=D
id=7
@=B
id=8
text=a
\t
\t\tb\r
loc=1 2 3
end

block 2
end

end'
prints "$(printf %b "$text")" decode "$idx" "$dat"
prints '0 46 0
-1 -1 0
46 4 0
@=D|id=7||@=B|id=8|text=a

	b'$'\r''|loc=1 2 3||end|end|' encode "$text"

prints '0 19 0
@=D|id=7||@=D||end|' \
	encode '\ntotal 1\n\nblock 0\n\n@=D\nid=7\n\n@=D\n\nend\n\nend\n\n'

# The server takes either of -1 and 0 as a block without objects.
prints 'total 3
block 1
@=D
id=7
end

end' decode '-1 5 0 0 16 0 16 0 0' '@=D\0id=7\0\0end\0\0\0'
prints 'total 1
end' decode '-1 -1 0' ''
prints '-1 -1 0' encode 'total 1\nend'

# The first block can have the number of the next object.
prints 'total 2
next 2147483648
block 1
end

end' decode '-1 -1 -2147483648 0 4 0' 'end\0'
prints '-1 -1 -2147483648
0 4 0
end|' encode 'total 2\nnext 2147483648\nblock 1\nend\nend\n'
prints '0 4 1073741825
-1 -1 0
end|' encode 'total 2\nnext 1073741825\nblock 0\nend\nend\n'

# Both files can end in their own length, with zeros before it.
prints 'total 1
block 0
@=D
id=7
end

end' decode '0 14 0 12' '@=D\0id=7\0\0end\0\0\0\016\0\0\0'

# Damaged saves.
fails 1 "dynconv: $tmp/idx: not an index of blocks: 0 bytes" decode '' ''
fails 1 "dynconv: $tmp/idx: not an index of blocks: 8 bytes" decode '-1 -1' ''
truncate -s $((12 * 1048577)) "$tmp/idx"
fails 1 "dynconv: $tmp/idx: not an index of blocks: 12582924 bytes" \
	./dynconv -d "$tmp/idx" "$tmp/dat"
past='past the end of the data'
fails 1 "dynconv: $tmp/idx: block 0: $past" decode '0 5 0' 'end\0'
fails 1 "dynconv: $tmp/idx: block 1: $past" decode '0 4 0 5 1 0' 'end\0'
fails 1 "dynconv: $tmp/idx: block 0: $past" decode '1 -1 0' 'end\0'
fails 1 "dynconv: $tmp/idx: block 0: no end" decode '0 4 0' 'end '
fails 1 "dynconv: $tmp/idx: block 0: no end" \
	decode '0 10 0' '@=D\0id=7\0\0end\0'
fails 1 "dynconv: $tmp/idx: block 0: more after the end" \
	decode '0 15 0' 'end\0@=D\0id=7\0\0x'
kind='want an object, such as @=D'
fails 1 "dynconv: $tmp/idx: block 0: $kind" decode '0 5 0' 'id=7\0'
fails 1 "dynconv: $tmp/idx: block 0: $kind" decode '0 4 0' '@=1\0'
fails 1 "dynconv: $tmp/idx: block 0: $kind" decode '0 5 0' '@=DD\0'
value='want a property, key=value'
fails 1 "dynconv: $tmp/idx: block 0: $value" decode '0 7 0' '@=D\0id\0'
fails 1 "dynconv: $tmp/idx: block 0: $value" decode '0 8 0' '@=D\0@=D\0'
fails 1 "dynconv: $tmp/idx: block 0: $value" \
	decode '0 15 0' '@=D\0a\nb=c\0\0end\0'

# An index that is cut off, or belongs to other data.
fails 1 "dynconv: $tmp/idx: its blocks have 4 bytes, but the data has 8" \
	decode '0 4 0' 'end\0end\0'
fails 1 "dynconv: $tmp/idx: its blocks have 8 bytes, but the data has 4" \
	decode '0 4 0 0 4 0' 'end\0'
for end in '\0\0\020\0\0\0' '\0x\016\0\0\0' '\0\0\016\0\0'; do
	fails 1 "dynconv: $tmp/idx: its blocks have 14 bytes, but the data has $(
		printf %b "$end" | wc -c | awk '{ print 14 + $1 }')" \
		decode '0 14 0' "@=D\0id=7\0\0end\0$end"
done
fails 1 "dynconv: $tmp/idx: not an index of blocks: 16 bytes" \
	decode '0 4 0 11' 'end\0'

# Wrong texts.
total='want the total number of blocks'
for in in '' '\n' 'total 2' 'total 2\nblock 1\n@=D\nid=7\n' \
	'total 2\nblock 1\nend\n\n'; do
	fails 1 "dynconv: $tmp/in.txt: the text is cut off" encode "$in"
done
fails 1 "dynconv: $tmp/in.txt:2: $total" encode '\nblock 0\nend\n'
fails 1 "dynconv: $tmp/in.txt:1: $total" encode 'total 0\n'
fails 1 "dynconv: $tmp/in.txt:1: $total" encode 'total -1\n'
fails 1 "dynconv: $tmp/in.txt:1: $total" encode 'total +1\n'
fails 1 "dynconv: $tmp/in.txt:1: $total" encode 'total 1 \n'
fails 1 "dynconv: $tmp/in.txt:1: $total" encode 'total 1048577\n'
fails 1 "dynconv: $tmp/in.txt:1: $total" encode 'total 18446744073709551617\n'
below='want a block below the total'
fails 1 "dynconv: $tmp/in.txt:2: $below" encode 'total 2\nblock 2\nend\n'
fails 1 "dynconv: $tmp/in.txt:2: $below" encode 'total 2\nblock -1\nend\n'
fails 1 "dynconv: $tmp/in.txt:2: $below" encode 'total 2\n@=D\nend\n'
fails 1 "dynconv: $tmp/in.txt:2: $below" encode 'total 2\ntotal 2\n'
fails 1 "dynconv: $tmp/in.txt:3: $below" encode 'total 2\nnext 7\nnext 7\nend\n'
fails 1 "dynconv: $tmp/in.txt:4: $below" \
	encode 'total 2\nblock 1\nend\nnext 7\nend\n'
next='want the number of the next object'
fails 1 "dynconv: $tmp/in.txt:2: $next" encode 'total 2\nnext -1\nend\n'
fails 1 "dynconv: $tmp/in.txt:2: $next" encode 'total 2\nnext 4294967296\nend\n'
fails 1 "dynconv: $tmp/in.txt:4: the block is there twice" \
	encode 'total 2\nblock 1\nend\nblock 1\nend\n'
fails 1 "dynconv: $tmp/in.txt:3: want an object, such as @=D" \
	encode 'total 2\nblock 1\nid=7\nend\n'
fails 1 "dynconv: $tmp/in.txt:3: want an object, such as @=D" \
	encode 'total 2\nblock 1\n\tb\nend\n'
fails 1 "dynconv: $tmp/in.txt:6: want an object, such as @=D" \
	encode 'total 2\nblock 1\n@=D\ntext=a\n\n\tb\nend\n'
fails 1 "dynconv: $tmp/in.txt:6: want an object, such as @=D" \
	encode 'total 2\nblock 0\n@=D\nend\nblock 1\nid=7\nend\n'
fails 1 "dynconv: $tmp/in.txt:4: want a property, key=value" \
	encode 'total 2\nblock 1\n@=D\nid\nend\n'
fails 1 "dynconv: $tmp/in.txt:4: want a property, key=value" \
	encode 'total 2\nblock 1\n@=D\nblock 2\nend\n'
fails 1 "dynconv: $tmp/in.txt:4: want a property, key=value" \
	encode 'total 2\nblock 1\n@=D\n\tid=7\nend\n'
fails 1 "dynconv: $tmp/in.txt:4: a zero byte" \
	encode 'total 2\nblock 1\n@=D\nid=7\0\nend\n'
fails 1 "dynconv: $tmp/in.txt:5: more after the end" \
	encode 'total 2\nblock 1\nend\nend\nblock 0\nend\nend\n'

# Files that cannot be read or written. The old save stays.
missing='No such file or directory'
fails 1 "dynconv: cannot open $tmp/none: $missing" \
	./dynconv -d "$tmp/none" "$tmp/dat"
fails 1 "dynconv: cannot open $tmp/none: $missing" \
	./dynconv -e "$tmp/none" "$tmp/i" "$tmp/d"
fails 1 "dynconv: cannot read $tmp: Is a directory" \
	./dynconv -e "$tmp" "$tmp/i" "$tmp/d"
le32 0 4 0 >"$tmp/idx"
printf 'end\0' >"$tmp/dat"
fails 1 "dynconv: cannot open $tmp/none: $missing" \
	./dynconv -d "$tmp/idx" "$tmp/none"
fails 1 "dynconv: cannot read $tmp: Is a directory" \
	./dynconv -d "$tmp/idx" "$tmp"
fails 1 "dynconv: cannot create $tmp/none/x: $missing" \
	./dynconv -d "$tmp/idx" "$tmp/dat" "$tmp/none/x"
fails 1 'dynconv: cannot write standard output: No space left on device' \
	full ./dynconv -d "$tmp/idx" "$tmp/dat"
fails 1 'dynconv: cannot write /dev/full: No space left on device' \
	./dynconv -d "$tmp/idx" "$tmp/dat" /dev/full
printf 'total 1\nblock 0\n@=D\nend\nend\n' >"$tmp/in.txt"
cp "$tmp/idx" "$tmp/old"
fails 1 "dynconv: cannot write $tmp/idx and $tmp/dat: File too large" \
	limited 0 ./dynconv -e "$tmp/in.txt" "$tmp/idx" "$tmp/dat"
printf 'total 100\nend\n' >"$tmp/wide.txt"
printf 'total 1\nblock 0\n@=D\ntext=%02000d\nend\nend\n' 0 >"$tmp/long.txt"
for name in wide long; do
	fails 1 "dynconv: cannot write $tmp/idx and $tmp/dat: File too large" \
		limited 1 ./dynconv -e "$tmp/$name.txt" "$tmp/idx" "$tmp/dat"
done
fails 1 "dynconv: cannot write $tmp/idx and $tmp/none/d: $missing" \
	./dynconv -e "$tmp/in.txt" "$tmp/idx" "$tmp/none/d"
fails 1 "dynconv: cannot write $tmp/none/i and $tmp/dat: $missing" \
	./dynconv -e "$tmp/in.txt" "$tmp/none/i" "$tmp/dat"
cp "$tmp/dat" "$tmp/olddat"
mkdir "$tmp/dir"
fails 1 "dynconv: cannot write $tmp/idx and $tmp/dir: Is a directory" \
	./dynconv -e "$tmp/in.txt" "$tmp/idx" "$tmp/dir"
fails 1 "dynconv: cannot write $tmp/dir and $tmp/dat: Is a directory" \
	./dynconv -e "$tmp/in.txt" "$tmp/dir" "$tmp/dat"
fails 1 "dynconv: cannot write $tmp/dir and $tmp/new: Is a directory" \
	./dynconv -e "$tmp/in.txt" "$tmp/dir" "$tmp/new"
ln -s idx "$tmp/link"
fails 1 "dynconv: $tmp/idx and $tmp/link are the same file" \
	./dynconv -d "$tmp/idx" "$tmp/dat" "$tmp/link"
fails 1 "dynconv: $tmp/dat and $tmp/dat are the same file" \
	./dynconv -d "$tmp/idx" "$tmp/dat" "$tmp/dat"
fails 1 "dynconv: $tmp/in.txt and $tmp/in.txt are the same file" \
	./dynconv -e "$tmp/in.txt" "$tmp/in.txt" "$tmp/dat"
fails 1 "dynconv: $tmp/x and $tmp/x are the same file" \
	./dynconv -e "$tmp/in.txt" "$tmp/x" "$tmp/x"
for name in idx dat; do
	cp "$tmp/in.txt" "$tmp/$name.tmp"
	fails 1 "dynconv: $tmp/$name.tmp and $tmp/$name.tmp are the same file" \
		./dynconv -e "$tmp/$name.tmp" "$tmp/idx" "$tmp/dat"
	same "the text in $name.tmp" "$tmp/$name.tmp" "$tmp/in.txt"
	rm "$tmp/$name.tmp"
done
same 'the index after failures' "$tmp/idx" "$tmp/old"
same 'the data after failures' "$tmp/dat" "$tmp/olddat"
is 'the files left by failures' "$(find "$tmp" -name '*.tmp' -o -name new)" ''

# Real saves.
# again dir objects: decode the save in dir and encode it again.
again() {
	prints '' ./dynconv -d "$1/dynidx0.mul" "$1/dynamic0.mul" \
		"$tmp/save.txt"
	prints "$2" grep -c '^@=[A-Z]$' "$tmp/save.txt"
	prints '' ./dynconv -e "$tmp/save.txt" "$tmp/idx" "$tmp/dat"
	same "the index of $1" "$tmp/idx" "$1/dynidx0.mul"
	same "the data of $1" "$tmp/dat" "$1/dynamic0.mul"
}
again ../testdata/demo/rundir/uogolddemo 7991
again ../testdata/world/uogolddemo 26168
is 'the files left by -e' "$(find "$tmp" -name '*.tmp')" ''

finish dynconv
