# mul

These tools print files of the client and the server as text, with a line for
each entry.

## cliloc

cliloc prints the messages of the client: the number, a tab, and the text in
UTF-8.

```
cliloc file.enu
```

For example:

```
$ cliloc cliloc.enu | grep 1016051
1016051	Bank of Magincia
```

From client 3.0.8z on, `cliloc.enu` has all of them, and others such as
`cliloc.deu` have many of them in another language. Until then they are in many
files, and the name of a file tells the numbers: `cliloc16.enu` starts at
1016000, `intloc02.enu` at 3002000, and `cliloc-1.enu` at 500000. From client
7.0.104.0 on `cliloc.enu` is packed, and cliloc reads it as it is.

## itemname

itemname prints the types of items and their names.

```
itemname tiledata.mul
```

It takes the file of the server, or of any client:

```
$ itemname tiledata.mul | grep 'metal chest'
0x09AB	metal chest
0x0E40	metal chest
0x0E41	metal chest
0x0E7C	metal chest
```

## itemres

itemres turns `itemres.mul` into text and back. That file tells the server what
an item of each type yields, such as the fruit of a tree.

```
itemres -d itemres.mul
itemres -e [in.txt]
```

`-d` prints the file as text, and `-e` turns the text, from a file or standard
input, into the file again:

```
$ itemres -d itemres.mul >itemres.txt
$ vi itemres.txt
$ itemres -e itemres.txt >itemres.new && mv itemres.new itemres.mul
```

A line such as `0x0C95 20 3 50 5 50` has:

| Number | Meaning |
|---|---|
| `0x0C95` | the type of the item |
| `20` | the resource, from 0 to 101 |
| `3` | its kind, which is 3 for all that one can take |
| `50` | the most that the item can have, and what a new one has |
| `5` | how much grows again |
| `50` | how much counts for the price |
