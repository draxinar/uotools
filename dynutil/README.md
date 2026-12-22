# dynutil

These tools change a saved world as text, which [dynconv](../dynconv/) makes
and turns back into a save. They write to standard output, and read standard
input where `in.txt` can be left out.

## dynmerge

dynmerge joins worlds, such as one with the players and one with everything
else.

```
dynmerge [-e x,y,WxH] in.txt ...
```

The first file counts most: an item of a later file is left out if an earlier
one has the same type at the same place, or a visible item with a script there
other than a corpse, such as a switch in another position. An item of type 1,
which clients do not draw, is left out only if the earlier one of that type has
all its scripts. A person or an animal is left out if an earlier file has the
same one there. What is in them is left out as well.

Each object needs a number of its own, so all that stays is numbered anew, from
1 on. A reference to something that is left out becomes one to what is there
instead, or else to nothing.

`-e` leaves an area to the first file: `-e 3328,2304,512x768` keeps the island
of Ocllo, which starts at 3328,2304 and is 512 x 768 tiles large, as that file
has it. Players of the other files stay even there.

With a single file, dynmerge only numbers it anew. The server gives each new
object the next number, and it has 1,073,741,823. This gives it back all that are
free:

```
$ dynconv -d dynidx0.mul dynamic0.mul world.txt
$ dynmerge world.txt >new.txt
$ dynconv -e new.txt dynidx0.mul dynamic0.mul
```

## dynremap

dynremap gives the world of the demo a place on the map of all Britannia.

```
dynremap [in.txt]
```

The map of the demo is the island of Ocllo, 512 x 768 tiles from 3328,2304 on,
and its 6,144 blocks get their numbers among the 393,216 of the whole map:

```
$ dynconv -d dynidx0.mul dynamic0.mul | dynremap >world.txt
```

## dynstrip

dynstrip takes objects out of a world. A reference to one of them becomes one to
nothing.

```
dynstrip -e kinds [in.txt]
dynstrip -p [in.txt]
dynstrip -c access.list [-v] [-m max] [in.txt]
```

`-e` removes the objects of some [kinds](../dynconv/README.md) with what is in
them: `-e PN` removes the players, and the people and creatures.

`-p` leaves only the players and what is theirs:

- what they carry and what is in their bank
- their pets, and the stable master who looks after one
- their corpses
- the messages that wait for them to come back, and the bounties on them
- every house, with its vendors, what stands within its outline and what is
  locked down beside it
- every ship, with what lies on its deck

What lies on open ground goes, whoever left it there. So do the tents and towers
that the server builds for a camp.

`-c` removes the characters of accounts that are missing from `access.list`, the
server's list of accounts. It also removes those without a name, and all but
five of each account, or `max`: those that have played longest stay. What a
character owns goes with it, unless it belongs to one that stays.

A house or ship belongs to its builder and to whoever has a key to it. It goes
when all of them go, and a key that lies in the house itself keeps it. What lies
between two houses goes with the nearer one, or with the last of two that are
equally near. The vendors in a house go with it, whoever hired them, and a pet of
two characters goes with the one that rides it.

`-v` names on standard error each character that goes, and why, and the houses,
ships, vendors and guildstones on the map that go with them. It also names a
house or ship that stays although nobody has it, because a key to it lies
somewhere.

dynstrip stops at a line of `access.list` that is damaged or cut off, at an
account behind a `#`, and at an account number that is there twice. Each can hide
an account, whose characters would go. Other lines that start with a `#` are
remarks.
