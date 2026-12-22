# wombat

Wombat is the script language of the Ultima Online demo server. Its scripts
hold most of the rules of the game: doors, combat, crafting and quests. The
server reads them as bytecode from `scripts/*.m`, with the names and strings
of all of them in `scripts/sdb.txt`. wombat turns that bytecode into source
text, and source text into bytecode.

```
wombat -d [-s sdb.txt] in.m [out.m]              decode bytecode
wombat -c [-r ref.m] [-s sdb.txt] in.m [out.m]   encode source text
wombat -f in.m [out.m]                           format source text
```

The result goes to `out.m`, or else to standard output. `-f` can also write
over `in.m`. `-s` names the file of strings, by default the `sdb.txt` of the
current directory.

To change a script of the server:

```
$ wombat -d -s scripts/sdb.txt scripts/3740.m 3740.m
$ cat 3740.m
inherits play;

trigger creation {
	setObjVar(this, "isInstrument", 0x01);
	setObjVar(this, "goodSound", 0x38);
	setObjVar(this, "badSound", 0x39);
	return(0x00);
}
$ vi 3740.m
$ wombat -c -s scripts/sdb.txt 3740.m scripts/3740.m
```

Do this while the server is down. It reads `sdb.txt` only once, so a script that
it loads later would get the wrong strings.

## Source text

- A comment runs from `//` to the end of the line, or from `/*` to `*/`.
  Bytecode leaves comments out, so keep the source. `-f` gives it the layout
  that `-d` writes, comments included.
- An integer has the size it is written with: `0x05` is a byte, `0x0005` a
  word and `0x00000005` a double word. A decimal number takes the smallest
  size that holds it.
- A name has up to 127 characters. After `inherits` it can also be a number, as
  many scripts have one for a name. The name of a script has up to 63, and its
  file is in lowercase.
- A string has up to 1,019 characters. It stays on its line and writes `\"` for
  a quote and `\\` for a backslash.
- `&&` and `||` evaluate both of their sides, so a function that does something
  needs an `if` of its own.
- `-c` refuses a bracket without its partner. The server hangs on one that stays
  open, and drops the rest of a function after a `}` too many. A `)` too many
  before a `;` passes, as 13 scripts of the demo have one.
- `-c` also refuses an `if`, `else`, `while`, `for` or `switch` without braces,
  as the server takes whatever comes next for the `{`. It hangs or crashes on
  `if (a) b = 1;`, and reads `else if (a)` as `else`.
- Otherwise wombat goes word by word, and the server takes the rest on trust.
  That of the demo hangs or crashes on `return 0;` without parentheses, on `-1`,
  which is `0 - 1` here, on a name that is not declared, and on a function with
  the wrong arguments, unless it just drops that. A trigger that it does not know
  damages its memory. ouo runs on, and its log names the first place where a
  script does something else than it says. Both read `a += 1` as `a = 1`, and a
  function that they do not know as a pair of parentheses.
- The server has room for 125 characters in the string of a trigger, for 2,045
  in strings side by side, and for 131 in the names of the parameters of a
  function, counting one more for each. It has room for 64 `else` one in the
  other, and for 128 `break` in a loop or `switch` with those around it.

## Strings

`-c` appends the names and strings that `sdb.txt` lacks. The file holds up to
65,536 of them, and several wombats can add to it at the same time.

The server reads the last line of the file twice, and a script can have the
index of the copy, as `tutdragon.m` of the demo does. So the first addition
starts with that line again.

## The same bytes again

Five values stand for each token, and the original compiler picked one at
random. wombat writes the first. With `-r ref.m` it takes the value of each
token from a compiled script, so source text gives back the exact bytes it
came from. Other names, numbers and strings leave the values around them alone.
After new tokens, or where some are gone, the later ones can get other values,
which mean the same to the server.

## Every script at once

```
convert.sh -d|-f [-s sdb.txt] srcdir dstdir
convert.sh -c [-r refdir] [-s sdb.txt] srcdir dstdir
```

runs wombat on every `.m` file of `srcdir`. With `-r`, the reference of a
script is the file of the same name in `refdir`, if there is one. Without
`-s`, `sdb.txt` is the one in `refdir`, or else in `srcdir`:

```
convert.sh -d scripts source
convert.sh -c -r scripts source build
```
