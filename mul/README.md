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
