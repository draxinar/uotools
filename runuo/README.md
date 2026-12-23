# runuo

These tools convert data of [RunUO](https://github.com/runuo/runuo), a server
for later clients, to files of the 1998 demo server.

## runuo2reg

runuo2reg prints the regions of Felucca in RunUO's `Data/Regions.xml` as a
`regions.txt` for the server.

```
runuo2reg Regions.xml
```

For example:

```
$ runuo2reg Data/Regions.xml >regions.txt
$ grep CITY_COVE regions.txt
   15  2200  1110    50    50  -127   127            0 CITY_COVE 47 0 0 0 0 Cove
   16  2200  1160    86    86  -127   127            0 CITY_COVE 47 0 0 0 0 Cove
```

Each line is a rectangle: its number, x, y, width, height, lowest and highest z,
and after a zero its name, the number of its music, three zeros, its light and a
description. The light of a dungeon is 30, full darkness. Elsewhere it is 0, and
the hour decides. The server knows by the start of the name what a region is:

| Name | Region |
|---|---|
| `CITY_` `JUSTICE_` | a town or another place with guards |
| `TOWN_` | a town without guards |
| `SAFELO_` | an inn, where a player who logs out is gone at once |
| `DUNGN_` | a dungeon |
| `HOUSING_NO_` | a place without houses |
| `NOSPELL_` | the jail, where spells fail |
| `CABBAGE_` `CARROT_` `COTTON_` `ONION_` `TURNIP_` `WHEAT_` | a field |
| `LIVESTK_` `SHEEP_` | a farm |

The underscore at the end is for readers, and the server also knows `INN` and
`TAVERN` for an inn and `DUNGEON` for a dungeon. So a region called City Ruins
would get guards, and Innkeeper's Hill would become an inn.

## runuo2tmpl

runuo2tmpl prints the server's `templatestable.dat`, and behind it a template
for each creature of `creatures.txt`.

```
runuo2tmpl creatures.txt Scripts Body.def templatestable.dat
```

`Scripts` is the directory of RunUO with that name.

```
$ runuo2tmpl creatures.txt RunUO/Scripts Body.def bank/templatestable.dat >new
$ grep -A 3 '^<610>' new
<610>
# FireGargoyle
<type           NORMAL { 4 1 }>
<hue            { 1652 1652 1 }>
```

- `creatures.txt` lists ten animals and monsters that the server lacks, each with
  a free number and the file of its class.
  [rundir](https://github.com/draxinar/rundir) has 40 more from this tool.
- `Body.def` comes with the client. It has older bodies for the new ones, so
  that every client can draw the creatures. The list needs the file of a client
  from 3.0.6e to 6.0.14.4.
- A fire gargoyle appears by itself once its template has the lines `frequency`,
  `region` and `regionlimit`, as those of the server do. On
  [ouo](https://github.com/draxinar/ouo), a game master also places one with
  `.spawn 610`.
- Hit points are 5/3 of RunUO's and armor is half of it, as for the creatures
  that both servers have. What a creature carries only now and then stays out,
  and so does what the server lacks.
