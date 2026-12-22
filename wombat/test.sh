#!/bin/bash
#
# test.sh: test wombat and convert.sh.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/check.sh
. ../scripts/check.sh
../scripts/testdata.sh scripts || exit 1

# bytes file: print the bytes of a file in hexadecimal.
bytes() {
	od -An -v -tx1 "$1" | tr -d ' \n'
}

# unhex bytes: write bytes that are given in hexadecimal.
unhex() {
	printf '%b' "$(printf %s "$1" | sed 's/../\\x&/g')"
}

# encode source [bytes]: encode source text against the strings a and "b",
# with the bytes as the reference, and print the result.
encode() {
	printf 'a\n"b"\n' >"$tmp/sdb.txt"
	echo "$1" >"$tmp/in.m"
	unhex "${2-}" >"$tmp/ref.m"
	./wombat -c -s "$tmp/sdb.txt" ${2+-r "$tmp/ref.m"} \
		"$tmp/in.m" >"$tmp/out.m" && bytes "$tmp/out.m"
}

# decode bytes: decode bytes against the strings a and "b", and print the
# source text.
decode() {
	printf 'a\n"b"\n' >"$tmp/sdb.txt"
	unhex "$1" >"$tmp/in.m"
	./wombat -d -s "$tmp/sdb.txt" "$tmp/in.m"
}

# format source: format source text and print it.
format() {
	echo "$1" >"$tmp/in.m"
	./wombat -f "$tmp/in.m"
}

usage='usage: wombat -d [-s sdb.txt] in.m [out.m]
       wombat -c [-r ref.m] [-s sdb.txt] in.m [out.m]
       wombat -f in.m [out.m]'
fails 2 "$usage" ./wombat
fails 2 "$usage" ./wombat in.m out.m
fails 2 "$usage" ./wombat -d
fails 2 "$usage" ./wombat -d in.m out.m more.m
fails 2 "$usage" ./wombat -d -c in.m out.m
fails 2 "$usage" ./wombat -d -r ref.m in.m out.m
fails 2 "./wombat: option requires an argument -- 's'"$'\n'"$usage" \
	./wombat -d -s
fails 2 "./wombat: invalid option -- 'x'"$'\n'"$usage" ./wombat -x in.m out.m
usage='usage: convert.sh -d|-f [-s sdb.txt] srcdir dstdir
       convert.sh -c [-r refdir] [-s sdb.txt] srcdir dstdir'
fails 2 "$usage" ./convert.sh
fails 2 "$usage" ./convert.sh -d "$tmp"
fails 2 "$usage" ./convert.sh "$tmp" "$tmp/dst"
fails 2 './convert.sh: illegal option -- x'$'\n'"$usage" \
	./convert.sh -x -d "$tmp" "$tmp/dst"
fails 2 "$usage" ./convert.sh -d -f "$tmp" "$tmp/dst"
fails 2 "$usage" ./convert.sh -d -r "$tmp" "$tmp" "$tmp/dst"
fails 1 "convert.sh: no scripts in $tmp" ./convert.sh -d "$tmp" "$tmp/dst"
is 'what convert.sh makes without scripts' "$(find "$tmp" -name dst)" ''
fails 1 'convert.sh: wombat.c is no directory' \
	./convert.sh -c -r wombat.c "$tmp" "$tmp/dst"

# Every token of the server has five values, and the encoder takes the
# first. Integers keep the width of their source.
small='inherits a;
trigger use { a = 0x01; a = 0x0203; a = 0x04050607; a = "b"; }'
want=be31103500003207
want+=b309103503009e3a
want+=10350000161fbd17013207
want+=10350000161f605b03023207
want+=10350000161f8f18070605043207
want+=10350000161f175d01003207
want+=b77e
prints "$want" encode "$small"
is 'a new name goes to the end of sdb.txt' \
	"$(cat "$tmp/sdb.txt")" $'a\n"b"\n"b"\nuse'

prints "$want" encode '// a comment
inherits a; /* two
lines */ trigger use { a = 0x01; a = 0x0203; a /* inside */ = 0x04050607;
a = "b"; } // the end'

# With -r, each token takes its value from the reference, here the last of
# the five. An edited integer keeps its own width.
ref=310b00001613e11501f63b
prints "$ref" encode 'a = 0x01;' "$ref"
prints 310b00001613605b3412f63b encode 'a = 0x1234;' "$ref"
prints 310b00001613e11502f63b encode 'a = 2;' "$ref"
prints 310b00001613bd1702f63b encode 'a = 2;' 310b000016133b0901000000f63b
prints 310b00001613e11502f63be3061e0c encode 'a = 2;' "${ref}e3061e0c"
prints 10350000161f605b05003207 encode 'a = 0x0005;'
prints 10350000161f8f18050000003207 encode 'a = 0x00000005;'

# A variable can be called default. The word is the keyword before a
# statement, a brace or the end.
prints f1301035030032073d5d103500000c3910350300b3393207 \
	encode 'int default; default a(default);'
prints 10350000161f103503003207103503003d263d5d \
	encode 'a = default /* a */; default ^ default'
prints 3d5d9e3a3d5db77e3d5d0d7f3d5d3d5d \
	encode 'default { default } default break default default'

# Many scripts of the server have a number for a name.
prints be31103503003207 encode 'inherits /* a */ 3740;'
prints 'inherits 3740;' ./wombat -d -s "$tmp/sdb.txt" "$tmp/out.m"
prints 'inherits 3740;' format 'inherits 3740;'
prints be31bd17033207bd17053207 encode 'inherits 0x03; 5;'

# The server adds the last line of sdb.txt twice, so index 2 of 2 is "b".
# The first addition writes that line again, which keeps the index. A last
# line without an end stays alone.
prints 'a = "b";' decode 10350000161f175d02003207
prints 175d02003207 encode '"b";' 175d02003207
prints 175d02003207103503003207 encode '"b"; new;' 175d02003207
echo 'more;' >"$tmp/in.m"
prints '' ./wombat -c -s "$tmp/sdb.txt" "$tmp/in.m" "$tmp/out.m"
is 'sdb.txt after two additions' "$(cat "$tmp/sdb.txt")" \
	$'a\n"b"\n"b"\nnew\nmore'
printf 'a\n"b"' >"$tmp/sdb.txt"
fails 1 "wombat: $tmp/ref.m: byte 0: sdb.txt has no such string" \
	./wombat -d -s "$tmp/sdb.txt" "$tmp/ref.m" "$tmp/out.m"

# String tokens in a row make one string, which takes one token without -r.
prints '"bb";' decode 175d01001d0a01003207
prints 175d01001d0a01003207 encode '"bb";' 175d01001d0a01003207
prints 175d0300f63b encode '"new";' 175d01001d0a0100f63b
prints 175d03003207 encode '"bb";'

# Every pair of tokens stays apart in source text, where brackets have their
# partners and statements their brackets. T_OFFSET has no text and comes back
# from the reference. The word default is left out, as it is a name before some
# of the others.
codes=$(sed -n 's/^\t\[\(.*\)\] = .* { 0x\(..\)\(..\),.*/\1 \3\2/p' tokens.c |
	awk '
	$1 == "TK_DEFAULT" || $1 ~ /^SM_[LR]/ ||
	    $1 ~ /^TK_(IF|ELSE|WHILE|FOR|SWITCH)$/ { next }
	$1 == "T_ID" { $2 = $2 "0000" }
	$1 == "T_STR" { $2 = $2 "0100" }
	$1 == "T_BYTE" { $2 = $2 "01" }
	$1 == "T_WORD" { $2 = $2 "2301" }
	$1 == "T_DWORD" { $2 = $2 "67452301" }
	{ print tolower($2) }')
is 'the number of token types' "$(wc -l <<<"$codes")" 47
brackets='0c39,b339 9e3a,b77e 9d40,0209'
pairs=
for i in $codes; do
	for j in $codes; do
		pairs+=$i$j
	done
	for j in $brackets; do
		pairs+=$i${j%,*}$i${j#*,}$i
	done
	# if, while, for and switch, and then else
	for j in c212 0631 aa7d b004; do
		pairs+=$i${j}0c39${i}b3399e3a${i}b77e
	done
	pairs+=${i}05339e3a${i}b77e
done
for i in $brackets; do
	for j in $brackets; do
		pairs+=${i%,*}${j/,/}${i#*,}${j/,/}
	done
done
unhex "$pairs" >"$tmp/in.m"
prints '' ./wombat -d -s "$tmp/sdb.txt" "$tmp/in.m" "$tmp/pairs.m"
is 'the bytecode of every token pair' \
	"$(encode "$(cat "$tmp/pairs.m")" "$pairs")" "$pairs"
is 'the layout of every token pair' \
	"$(format "$(cat "$tmp/pairs.m")")" "$(cat "$tmp/pairs.m")"

# damaged offset message bytes: check what wombat says about bytecode.
damaged() {
	fails 1 "wombat: $tmp/in.m: byte $1: $2" decode "$3"
}
damaged 0 'bad token' "$(printf TR_USE | od -An -tx1 | tr -d ' ')"
damaged 2 'bad token' 32070000
damaged 6 'bad token' 10350000161fbd17
damaged 4 'bad token' 1035000016
damaged 4 'sdb.txt has no such name' 3207320710350300
damaged 4 'sdb.txt has no such name' 3207320710350100
damaged 4 'sdb.txt has no such string' 32073207175d0100175d0300
damaged 6 'bad token' 1035000032070010350000
damaged 6 'bad token' 10350000320700
: >"$tmp/sdb.txt"
unhex 10350000 >"$tmp/in.m"
fails 1 "wombat: $tmp/in.m: byte 0: sdb.txt has no such name" \
	./wombat -d -s "$tmp/sdb.txt" "$tmp/in.m" "$tmp/out.m"
printf 'b-c\n1a\n\nif\n7\n' >"$tmp/sdb.txt"
for name in 10350{0,1,2,3,4}00 be311035{00,01}00; do
	unhex "$name" >"$tmp/in.m"
	fails 1 "wombat: $tmp/in.m: byte $((${#name} / 2 - 4)): $(
		)sdb.txt has no such name" \
		./wombat -d -s "$tmp/sdb.txt" "$tmp/in.m" "$tmp/out.m"
done

# An entry of sdb.txt fits the 1,024 bytes the server has for a line, or the
# 128 for a name, and its index fits in 16 bits.
long=$(printf '%01019d' 0)
prints 175d03003207 encode "\"$long\";"
is 'the longest line of sdb.txt' "$(wc -L <"$tmp/sdb.txt")" 1021
fails 1 "wombat: $tmp/in.m:2: more than 1019 characters" \
	encode $'\n'"\"0$long\";"
long=$(printf 'a%0126d' 0)
prints 103503003207 encode "$long;"
fails 1 "wombat: $tmp/in.m:1: more than 127 characters" encode "a$long;"
seq 65534 >"$tmp/sdb.txt"
echo 'last;' >"$tmp/in.m"
prints '' ./wombat -c -s "$tmp/sdb.txt" "$tmp/in.m" "$tmp/out.m"
is 'the last index' "$(bytes "$tmp/out.m")" 1035ffff3207
echo 'next;' >"$tmp/in.m"
fails 1 "wombat: $tmp/in.m:1: sdb.txt is full" \
	./wombat -c -s "$tmp/sdb.txt" "$tmp/in.m" "$tmp/out.m"

# A string takes an entry in quotes. The name bank has the letters of "an"
# after its first, but the server would read it as "ank".
printf 'bank\n"an "\n' >"$tmp/sdb.txt"
echo 'a = "an";' >"$tmp/in.m"
prints '' ./wombat -c -s "$tmp/sdb.txt" "$tmp/in.m" "$tmp/out.m"
is 'a string beside a name with its letters' \
	"$(cat "$tmp/sdb.txt")" $'bank\n"an "\n"an "\na\n"an"'

# New entries go after the bytes that sdb.txt has, whatever its line ends.
printf 'a\r\n"b"\r\n' >"$tmp/sdb.txt"
echo 'new = "string";' >"$tmp/in.m"
prints '' ./wombat -c -s "$tmp/sdb.txt" "$tmp/in.m" "$tmp/out.m"
is 'sdb.txt with CRLF' "$(cat "$tmp/sdb.txt")" \
	$'a\r\n"b"\r\n"b"\r\nnew\r\n"string"\r'
printf 'a\n"b"' >"$tmp/sdb.txt"
prints '' ./wombat -c -s "$tmp/sdb.txt" "$tmp/in.m" "$tmp/out.m"
is 'sdb.txt without a last line end' \
	"$(cat "$tmp/sdb.txt")" $'a\n"b"\nnew\n"string"'
: >"$tmp/sdb.txt"
prints '' ./wombat -c -s "$tmp/sdb.txt" "$tmp/in.m" "$tmp/out.m"
is 'an empty sdb.txt' "$(cat "$tmp/sdb.txt")" $'new\n"string"'

# Several can add to one file at a time.
seq 9000 >"$tmp/sdb.txt"
for i in {1..20}; do
	echo "a$i = \"b$i\";" >"$tmp/$i.m"
	./wombat -c -s "$tmp/sdb.txt" "$tmp/$i.m" "$tmp/$i.out" &
done
wait
for i in {1..20}; do
	./wombat -d -s "$tmp/sdb.txt" "$tmp/$i.out" | cmp - "$tmp/$i.m"
done >"$tmp/differ" 2>&1
is 'the scripts of twenty at a time' "$(cat "$tmp/differ")" ''
is 'the lines they add' "$(wc -l <"$tmp/sdb.txt")" 9041

# A file that cannot grow serves for the names and strings it has. A pipe
# does too.
fixed=/proc/sys/kernel/ostype
reason=$( (: >>"$fixed") 2>&1)
echo Linux >"$tmp/in.m"
prints '' ./wombat -c -s "$fixed" "$tmp/in.m" "$tmp/out.m"
is 'the name in it' "$(bytes "$tmp/out.m")" 10350000
prints '' ./wombat -c -s <(echo Linux) "$tmp/in.m" "$tmp/out.m"
is 'the name from a pipe' "$(bytes "$tmp/out.m")" 10350000
echo Unix >"$tmp/in.m"
fails 1 "wombat: cannot write $fixed: ${reason##*: }" \
	./wombat -c -s "$fixed" "$tmp/in.m" "$tmp/out.m"

# A result can go to a device.
prints Unix ./wombat -f "$tmp/in.m" /dev/stdout

# Files that are missing, or that cannot grow.
none='No such file or directory'
fails 1 "wombat: cannot open $tmp/none: $none" \
	./wombat -d -s "$tmp/sdb.txt" "$tmp/none" "$tmp/out.m"
fails 1 "wombat: cannot open $tmp/none: $none" \
	./wombat -d -s "$tmp/none" "$tmp/in.m" "$tmp/out.m"
fails 1 "wombat: cannot open $tmp/none: $none" \
	./wombat -r "$tmp/none" -c -s "$tmp/sdb.txt" "$tmp/in.m" "$tmp/out.m"
fails 1 "wombat: cannot read $tmp: Is a directory" \
	./wombat -c -s "$tmp/sdb.txt" "$tmp" "$tmp/out.m"
fails 1 "wombat: cannot read $tmp: Is a directory" \
	./wombat -c -s "$tmp" "$tmp/in.m" "$tmp/out.m"
fails 1 "wombat: cannot create $tmp/none/out.m.tmp: $none" \
	./wombat -c -s "$tmp/sdb.txt" "$tmp/in.m" "$tmp/none/out.m"
fails 1 'wombat: cannot write standard output: No space left on device' \
	full ./wombat -f "$tmp/in.m"
echo old >"$tmp/out.m"
fails 1 "wombat: cannot write $tmp/out.m: File too large" \
	limited 0 ./wombat -c -s "$tmp/sdb.txt" "$tmp/in.m" "$tmp/out.m"
seq 1000 1203 >"$tmp/sdb.txt"
cp "$tmp/sdb.txt" "$tmp/before"
fails 1 "wombat: cannot write $tmp/sdb.txt: File too large" \
	limited 1 ./wombat -c -s "$tmp/sdb.txt" "$tmp/in.m" "$tmp/out.m"
same 'sdb.txt after a failed write' "$tmp/sdb.txt" "$tmp/before"
is 'the output after failed writes' "$(cat "$tmp"/out.m)" old
is 'what failed writes leave' "$(compgen -G "$tmp/*.tmp")" ''

# What goes to a closed standard output or error stays out of sdb.txt.
quiet() { "$@" >&-; }
silent() { "$@" 2>&-; }
printf 'a\n"b"\n' >"$tmp/sdb.txt"
cp "$tmp/sdb.txt" "$tmp/before"
echo 'a = "b";' >"$tmp/in.m"
fails 1 'wombat: cannot write standard output: Bad file descriptor' \
	quiet ./wombat -c -s "$tmp/sdb.txt" "$tmp/in.m"
echo '"' >"$tmp/in.m"
fails 1 '' silent ./wombat -c -s "$tmp/sdb.txt" "$tmp/in.m"
same 'sdb.txt after that' "$tmp/sdb.txt" "$tmp/before"

# convert.sh goes on after a script that fails. A new script has no
# reference.
mkdir "$tmp/src" "$tmp/ref"
printf 'a\n"b"\n' >"$tmp/ref/sdb.txt"
echo 'a = 1;' >"$tmp/src/1.m"
echo 'a = "1;' >"$tmp/src/2.m"
echo 'a = 3;' >"$tmp/src/3.m"
echo 'a = 4;' >"$tmp/src/4.m"
unhex 310b00001613e11501f63b >"$tmp/ref/1.m"
cp "$tmp/ref/1.m" "$tmp/ref/2.m"
cp "$tmp/ref/1.m" "$tmp/ref/4.m"
fails 1 "wombat: $tmp/src/2.m:1: string has no end
convert.sh: 1 of 4 scripts failed" \
	./convert.sh -c -r "$tmp/ref" "$tmp/src" "$tmp/dst"
is 'the scripts around the bad one' \
	"$(cd "$tmp/dst" && for i in *; do echo "$i $(bytes "$i")"; done)" \
	'1.m 310b00001613e11501f63b
3.m 10350000161fbd17033207
4.m 310b00001613e11504f63b'

fails 1 "$(LC_ALL=C mkdir -p "$tmp/in.m" 2>&1)" \
	./convert.sh -d "$tmp/ref" "$tmp/in.m"

# The new strings have the same order in every language.
mkdir "$tmp/new"
echo 'a = "x";' >"$tmp/new/B.m"
echo 'a = "y";' >"$tmp/new/a.m"
language=$(locale -a | grep -im 1 '^en_US\.utf-*8$')
LC_ALL=${language:-C} prints '' \
	./convert.sh -c -s "$tmp/sdb.txt" "$tmp/new" "$tmp/coded"
is 'the order of new strings' "$(tail -n 2 "$tmp/sdb.txt")" $'"x"\n"y"'

# It finds wombat beside itself, also through a link.
ln -s "$PWD/convert.sh" "$tmp/convert"
for script in "$PWD/convert.sh" "$tmp/convert"; do
	(cd "$tmp" && "$script" -d ref elsewhere) >"$tmp/out" 2>&1
	is "${script##*/} elsewhere" \
		"$? $(cat "$tmp/out" "$tmp/elsewhere/1.m")" '0 a = 0x01;'
	rm -r "$tmp/elsewhere"
done

# The formatter writes the decoder's layout and keeps the comments.
cat >"$tmp/messy.m" <<'END'
// top of the file
inherits   itemmanip;// after a line
/* on its own line */
trigger use{
/* two
   lines */
int a=10;
   int b =0x2;
int c = a /* inside an expression */ / b;
webBrowse( this,"http://www.owo.com/" );// // not in the string
if(c>0){barkTo(this,user,"say \"ok\"");}else{return(1);}
c = a // before an operator
+b;
c = f(a // before a comma
,b // before a parenthesis
);
switch(a){
// before a case
case 1 // after a case
a=2;break;
/* before the default */ default
a=3; /* two */ /* on a line */
// before a brace
}
return(0);
}
// the end
END
cat >"$tmp/neat.m" <<'END'
// top of the file
inherits itemmanip; // after a line

/* on its own line */
trigger use {
	/* two
   lines */
	int a = 0x0A;
	int b = 0x02;
	int c = a
	/* inside an expression */
	/ b;
	webBrowse(this, "http://www.owo.com/"); // // not in the string
	if (c > 0x00) {
		barkTo(this, user, "say \"ok\"");
	} else {
		return(0x01);
	}
	c = a // before an operator
	+ b;
	c = f(a // before a comma
	, b // before a parenthesis
	);
	switch(a) {
		// before a case
	case 0x01 // after a case
		a = 0x02;
		break;
		/* before the default */
	default
		a = 0x03;
		/* two */
		/* on a line */
		// before a brace
	}
	return(0x00);
}
// the end
END
prints '' ./wombat -f "$tmp/messy.m" "$tmp/out.m"
same 'the layout of a messy source' "$tmp/out.m" "$tmp/neat.m"
prints '' ./wombat -f "$tmp/neat.m" "$tmp/out.m"
same 'the layout of a formatted source' "$tmp/out.m" "$tmp/neat.m"
cp "$tmp/messy.m" "$tmp/out.m"
prints '' ./wombat -f "$tmp/out.m" "$tmp/out.m"
same 'a source formatted in place' "$tmp/out.m" "$tmp/neat.m"
ln -s neat.m "$tmp/link.m"
for mode in -c -d; do
	fails 1 "wombat: $tmp/neat.m and $tmp/link.m are the same file" \
		./wombat $mode -s "$tmp/sdb.txt" "$tmp/neat.m" "$tmp/link.m"
	fails 1 "wombat: $tmp/sdb.txt and $tmp/sdb.txt are the same file" \
		./wombat $mode -s "$tmp/sdb.txt" "$tmp/neat.m" "$tmp/sdb.txt"
done
same 'the source after that' "$tmp/neat.m" "$tmp/out.m"
is 'the bytecode of a formatted source' \
	"$(encode "$(cat "$tmp/neat.m")")" "$(encode "$(cat "$tmp/messy.m")")"

prints 'a b 0x05 c;' format 'a b 5 c;'
prints $'a++;\na = b + ++ c;' format 'a++; a = b + ++c;'
prints $'/* a\nb */' format $'/* a\r\r\r\nb */\r'
prints $'/* *\r/ */' format $'/* *\r/ */'
prints $'// a\n// b' format $'// a \n// b\r'
prints 'a((b];' format 'a ( ( b ] ;'

# A mistake in the source writes nothing.
# mistake message source: check what wombat says about a source.
mistake() {
	fails 1 "wombat: $tmp/in.m:$1" encode "$2"
	fails 1 "wombat: $tmp/in.m:$1" format "$2"
}
mistake '2: comment has no end' $'a = 1; /* one */\n/* two\nb = 2;'
mistake '2: string has no end' $'a = "one";\nb = "two;\nc = 3;'
mistake '1: string has no end' 'new = "'
mistake '1: unknown escape in string' 'new = "a\n";'
mistake '3: unexpected character :' $'/* 1\n2 */\nnew : 2;'
mistake '1: unexpected character 0x07' $'new \a 2;'
mistake '1: bad number 0x' 'new = 0x;'
mistake '1: bad number 12g' 'new = 12g;'
mistake '1: bad number 0x100000000' 'new = 0x100000000;'
mistake '1: bad number 99999999999999999999' 'new = 99999999999999999999;'

# lone message source: check what -c says about a bracket without a partner, or
# a statement without its brackets.
lone() {
	fails 1 "wombat: $tmp/in.m:$1" encode "$2"
}
lone '1: { has no }' $'a {\n\tb(c);\n'
lone '2: ( has no )' $'a {\n\tb(c;\n}'
lone '2: [ has no ]' $'a {\n\tb(c[0);\n}'
lone '2: ) has no (' $'a {\n\tif (b)) {\n\t}\n}'
lone '2: ] has no [' $'a {\n\tb(c]);\n}'
lone '3: } has no {' $'a {\n}\n}'
lone '1: ( has no )' 'a = ("(" /* ) */'
lone '1: ) has no (' 'a = b)'
lone '1: ) has no (' 'a = b) // c;'
lone '2: if has no {' $'a {\n\tif (b)\n\t\tc(d);\n}'
lone '3: else has no {' $'a {\n\tif (b) {\n\t} else if (c) {\n\t}\n}'
lone '2: while has no {' $'{\n\twhile ((a) || (b)) /* { */ c();\n}'
lone '1: for has no {' 'for (a = 1; a < 2; a++);'
lone '1: switch has no {' 'switch(a)'
lone '1: else has no {' 'else'
lone '1: if has no (' 'if'
lone '1: while has no (' 'while { }'
lone '2: if has no {' $'if (a) {\nif (b) c;\n}\nelse d;'
is 'sdb.txt after mistakes' "$(cat "$tmp/sdb.txt")" $'a\n"b"'
prints 10350000161f10350300b3393207 encode 'a = b);'
prints 10350000161f10350300b3393207 encode $'a = b) /* c */ // d\n;'
prints c2120c3910350000b3399e3ab77e05339e3ab77e encode \
	$'if // a\n(a /* ) */) /* b */\n{ } // c\nelse /* if */ { }'
cp "$tmp/neat.m" "$tmp/old.m"
echo '"' >"$tmp/in.m"
fails 1 "wombat: $tmp/in.m:1: string has no end" \
	./wombat -f "$tmp/in.m" "$tmp/old.m"
same 'the output after a mistake' "$tmp/old.m" "$tmp/neat.m"
prints 8f18ffffffff3207175d01003207 encode '4294967295; "b";'
unhex 10350000 >"$tmp/in.m"
fails 1 "wombat: $tmp/in.m: not a text file" \
	./wombat -f "$tmp/in.m" "$tmp/out.m"

# Every script of the demo server decodes to its reference source. From
# that source, -r rebuilds the original bytes, and an encoder without -r
# writes bytes that decode to the same source. So does one that gets the
# script before as the reference. The source is in the formatter's layout
# already. In tutdragon.m, the reference shows the second copy of the last
# string, Q6AB without its first letter, as "".
demo=../testdata/scripts/rundir
src=$tmp/source
cp -r "$demo/scripts.wombat" "$src"
sed -i 's/attachScript(corpse, "")/attachScript(corpse, "6AB")/' \
	"$src/tutdragon.m"
mkdir "$tmp/encoded" "$tmp/plain" "$tmp/other"
cp "$demo"/scripts/*.txt "$tmp/encoded"
cp "$demo/scripts/sdb.txt" "$tmp/other"
cp "$demo/scripts/sdb.txt" "$tmp"
ref=$demo/scripts/human.m
for f in "$src"/*.m; do
	./wombat -c -s "$tmp/other/sdb.txt" -r "$ref" "$f" "$tmp/other/${f##*/}"
	ref=$demo/scripts/${f##*/}
done &
./convert.sh -d "$demo/scripts" "$tmp/decoded" &
./convert.sh -c -s "$tmp/encoded/sdb.txt" -r "$demo/scripts" \
	"$src" "$tmp/encoded" &
./convert.sh -f "$src" "$tmp/formatted" &
for f in "$src"/*.m; do
	./wombat -c -s "$tmp/sdb.txt" "$f" "$tmp/plain/${f##*/}"
done
./convert.sh -d -s "$tmp/sdb.txt" "$tmp/plain" "$tmp/again"
wait
./convert.sh -d "$tmp/other" "$tmp/third"
same 'the demo scripts decoded' "$tmp/decoded" "$src"
same 'the demo scripts encoded with -r' "$tmp/encoded" "$demo/scripts"
same 'the demo scripts encoded and decoded' "$tmp/again" "$src"
same 'the demo scripts with the wrong reference' "$tmp/third" "$src"
same 'the demo scripts formatted' "$tmp/formatted" "$src"

finish wombat
