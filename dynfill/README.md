# dynfill

These tools make what Britannia has and the world of the 1998 demo lacks. They
read the files of a server, such as
[draxinar/rundir](https://github.com/draxinar/rundir), and write a world as
text, for [dynmerge](../dynutil/) to join with others. Decoration, signs and
most teleporters are those of [RunUO](https://github.com/runuo/runuo), and most
doors those of [UOX3](https://github.com/UOX3DevTeam/UOX3). They come from the
files of these two.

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
