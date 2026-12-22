# dynutil

These tools change a saved world as text, which [dynconv](../dynconv/) makes
and turns back into a save. They write to standard output, and read standard
input where `in.txt` can be left out.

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
