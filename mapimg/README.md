# mapimg

mapimg draws the map from above in the colors of the client's radar. It writes
the picture to standard output as a PPM file.

```
mapimg [-nrst] [-a x,y,WxH] [-g scale] [-k kinds] [-m resource] [-z max] dir ...
```

It takes each file from the first directory that has it:

| Option | Draws | Files |
|---|---|---|
| | the ground | `map0.mul` `radarcol.mul` |
| `-t` | the ground with its textures | `tiledata.mul` `texidx.mul` `texmaps.mul` |
| `-s` | the items that are part of the map | `staidx0.mul` `statics0.mul` |
| `-z max` | those items up to a height | `staidx0.mul` `statics0.mul` |
| `-m resource` | the blocks whose ground yields a resource, in red | `itemres.mul` |
| `-k kinds` | the objects of some kinds in a saved world | `dynidx0.mul` `dynamic0.mul` |
| `-r` | the outlines of the regions | `regions.txt` |
| `-n` | the outlines and the names | `regions.txt` `fonts.mul` |

`-a` draws a part of the map, and `-g` makes a tile 1 to 64 pixels wide.
Textures show from about 4 pixels on. Names keep clear of each other, and those
that find no room are left out. From 4 pixels on there is room for nearly all.

This draws the middle of Britain with its containers, and without its roofs:

```
$ mapimg -n -z 19 -k C -a 1400,1560,150x110 -g 6 ~/t2a ~/rundir/uogolddemo |
	magick - britain.png
```

The map is the one of a client from 1997 to 2005 (6144 x 4096 tiles), of a later
one up to 7.0.24.2 (7168 x 4096), or of the demo (512 x 768 tiles from 3328,2304
on).

## Kinds

| Kind | Color | Kind | Color |
|---|---|---|---|
| `P` player | red | `D` item | yellow |
| `N` person or creature | cyan | `C` container | orange |
| `S` shopkeeper | blue | `W` weapon | purple |
| `G` guard | white | `B` bulletin board | magenta |
| `M` other mobile | dark orange | `X` corpse | pink |
| `E` egg | green | `Z` signpost | light green |

## Resources

The ground yields 1 insects, 3 caves, 4 cropland, 8 crops, 15 fish, 19 forest,
27 grass, 39 jungle, 44 metal, 45 mountains, 49 sand, 52 snow, 55 swamp,
57 water, 71 dirt, 73 coastline and 77 lava.
