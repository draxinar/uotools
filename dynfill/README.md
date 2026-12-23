# dynfill

These tools make what Britannia has and the world of the 1998 demo lacks. They
read the files of a server, such as
[draxinar/rundir](https://github.com/draxinar/rundir), and write a world as
text, for [dynmerge](../dynutil/) to join with others. Decoration, signs and
most teleporters are those of [RunUO](https://github.com/runuo/runuo), and most
doors those of [UOX3](https://github.com/UOX3DevTeam/UOX3). They come from the
files of these two.

## dynfill.sh

dynfill.sh makes a whole world: the save of the demo and all that the tools
below add to it. It is Britannia as it was early in 1999.

```
dynfill.sh [-l] [-o dir] [rundir]
```

The new `dynidx0.mul` and `dynamic0.mul` go to `dir`, or else to `out`. The map
is the one in `rundir`, the directory of a server, or else that of
draxinar/rundir. The script builds the tools, and downloads what it needs into
`testdata/`.

- RunUO also has what came later: the champions, the orc caves, the star room,
  Khaldun, the quests and the ferry of Skara Brae. With `-l`, the world has it
  too.
- The players, creatures and eggs of the demo go, with all people but its five
  shopkeepers and its guard, and so do the scripts of its tutorial. The items on
  its island, Ocllo, stay for good, and the server fills its empty containers
  like those of other towns. The bank there has the sign of the counselors in
  the demo, and gets its own.
- The server adds the creatures when it starts on the new world.

## dynmigrate.sh

dynmigrate.sh makes the same world around the players of a save, and keeps what
is theirs, as [dynstrip -p](../dynutil/) does.

```
dynmigrate.sh [-l] -S savedir [-o dir] [rundir]
dynmigrate.sh -w world -S savedir [-o dir]
```

With `-l`, the world has what came later too. `-w` takes the world that
dynfill.sh has put in the directory `world`, and the tools as they are, so it
also runs on a server without a compiler, which needs this script, dynconv,
dynmerge, dynremap and dynstrip, each in its directory.

Stop the server first. Its `access.list`, with the accounts, stays as it is.
Remove its `resbank.mul`, if there is one: it has only what the creatures of the
old world left for new ones, and the server makes a full one. Everything gets a
new number, so macros of players that name an object by its number need it again.

## decofill

decofill places the furniture, signs and other decoration of RunUO.

```
decofill tiledata.mul itemres.mul regions.txt cliloc.enu [addon.cs ...] file.cfg ...
```

The `.cs` files are those of `Scripts/Items/Addons` in RunUO, with the pieces of
what takes up more than one tile, such as a bed. The `.cfg` files are those of
`Data/Decoration/Britannia` and `Data/Decoration/Felucca`. Those in
[data/decoration](data/decoration/) have the same form, and add gates,
fireplaces and levers. Everything stays at its place for good.

- What stands in a town belongs to someone. Nobody can eat the food there, or
  use up the cloth, wood and ore.
- The server fills a container again once it has at most two things in it, if
  there is something for it in its region, as in `BAKER_BRITAIN`.
- A tree that shows fruit has some, which grows again.
- A lever that is listed in both positions is there once.
- What would block a door of an earlier file is left out, such as a fence where
  a gate is.
- `WaterVatSouth`, `WaterVatEast` and `ChampionSkullPlatform` are left out.
- `cliloc.enu`, from client 3.0.8z or later, has the text of the signs.

## doorfill

doorfill hangs the doors of UOX3, and doors in the other openings of walls in
towns, by the rule of RunUO.

```
doorfill map0.mul staidx0.mul statics0.mul tiledata.mul doors.jsdata DoorGenerator.cs [world.txt]
```

`doors.jsdata` is a list such as UOX3's `felucca_doors.jsdata`, and
`Scripts/Misc/DoorGenerator.cs` of RunUO names the towns and the types of wall.
An opening is one or two tiles wide. A door needs a floor, and nothing may be in
its way, on the map or in the world, which has the other doors, and comes from
standard input if no file is given. A door of the list needs something on both
sides of the opening, such as a wall.

On the demo's part of the map, the list and the rule both find the places of all
68 doors of the demo. The list has all hinges on the right side, and the rule
those of 57 doors.

## scriptfill

scriptfill places the objects that scripts bring to life, from tables such as
those in [data/scripts](data/scripts/): moongates, teleporters, shrines, bounty
boards, the doors, switches and traps of dungeons, and the masters of bounties,
town criers and guilds.

```
scriptfill tiledata.mul regions.txt world.txt file.cfg ...
```

A line of a table has the place of an object, its type and its scripts. The
server keeps an object of the type `-` to itself:

```
5425 1875 13 0x1092 cov1_gas_trap_switch
512 1559 0 - teleporter @loc dest 5394 127 0
5493,200,3x8 0x1092 sha_teler_switch + sha_switch_hint
```

- An area such as `5493,200,3x8` stands for the places of all items of the type
  that the world has there, and of levers in either position. That world is the
  one of decofill.
- A script has the values of its variables behind it, each with its kind: `int`,
  `str`, `loc`, `obj` or `lis`. With `@`, a variable is one of the object.
- The scripts are those of draxinar/rundir. Its server runs a script's trigger
  `creation` when it makes an object, but not when it loads one, so the tables
  give the values that the trigger sets.
- Some places are a guess, and the tables say so.

## teleporters.awk

teleporters.awk makes a table for scriptfill with the teleporters and serpent
pillars of RunUO.

```
awk -f teleporters.awk table.cfg ... GenTeleporter.cs decoration.cfg ...
```

They are in `Scripts/Commands/GenTeleporter.cs` and in the decoration. The other
tables have stairs and teleporters with scripts of their own, and take the place
of those of RunUO.

## signfill

signfill places the signs of Britannia, from lists such as RunUO's
`Data/signs.cfg`.

```
signfill cliloc.enu signs.cfg ...
```

A line has the map, the type of the sign, its place and its text, which can be
the number of a message in the client's `cliloc.enu`, from client 3.0.8z or
later:

```
0 3007 1640 1688 32 #1016045
0 3084 2732 2192 0 A place fer yer stuff
0 3083 2232 1199 0 -
0 2978 3778 2256 20
```

The first line for a type at a place counts, and with the text `-` there is no
such sign. A post has no text. [data/signs.cfg](data/signs.cfg) comes before
RunUO's list. It has signs that RunUO lacks, and some that RunUO has in another
place. Some of its places and types are a guess, and it says so.

## treefill

treefill puts a fruit tree on each fruit tree of the map.

```
treefill staidx0.mul statics0.mul tiledata.mul itemres.mul
```

Those of the map are only part of its picture, and one picks fruit from an item.
