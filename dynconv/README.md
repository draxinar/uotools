# dynconv

The server saves the objects of the world in `dynidx0.mul` and `dynamic0.mul`.
dynconv turns the two files into text, and the text back into the same files.

```
dynconv -d dynidx.mul dynamic.mul [out.txt]   decode a save
dynconv -e in.txt dynidx.mul dynamic.mul      encode a text
```

`-d` writes to standard output without `out.txt`.

The server saves the world when it stops, so stop it first to change the
world by hand:

```
$ dynconv -d dynidx0.mul dynamic0.mul world.txt
$ vi world.txt
$ dynconv -e world.txt dynidx0.mul dynamic0.mul
```

## Text

```
total 393216
block 96753
@=C
id=1073749932
type=3703
cloc=1507 3982 -3
loc=1507 3982 -3
home=1507 3982 -3
wom_scr=nodecay 0
wom_var=int overloadedWeight 254
end

end
```

The first line gives the number of blocks of the map, which have 8 x 8 tiles
and go from north to south, column after column. The demo has 6,144 blocks and
all of Britannia 393,216. After it comes each block with objects: its number,
the objects, and `end`. The last line is `end` once more, so a text that is cut
off shows.

If the save has the number that the server gives to its next new object, the
second line is `next` with this number. Otherwise the server goes on from the
highest number of the world.

An object is a line with its kind, and a line for each property:

| Kind | Object | Kind | Object |
|---|---|---|---|
| `@=P` | player | `@=D` | item |
| `@=N` | person or creature | `@=C` | container |
| `@=S` | shopkeeper | `@=W` | weapon |
| `@=G` | guard | `@=B` | bulletin board |
| `@=M` | other mobile | `@=X` | corpse |
| `@=E` | egg, which spawns creatures | `@=Z` | signpost |

- `id` is the number of the object.
- `type` is the tile that it shows.
- `loc` is its place, and `cont` the number of the container that it is in.
- `wom_scr` is a script that it runs, with the number of its own variables and
  these, and `wom_var` a variable for all of its scripts.

The server drops a wrong object without a word, such as one whose number is 0 or
taken, whose container comes later or in another block, or that is off the map.
[dynmerge](../dynutil/) gives each object a number of its own.

A string can have several lines, as the pages of books in older saves do. The
next ones start with a tab, also if they are empty, so keep the space at the
ends of lines:

```
wom_var=str bookPage00 In\ Trinsic\ there\ is
	a\ bank.
```
