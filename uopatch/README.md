# uopatch

Origin kept the client of Ultima Online up to date with patches. A patch is
an `.rtp` file in the format of Pocket Soft's RTPatch, with a `.pat` file
beside it that gives its place in the order. They are kept at
<https://mirror.ashkantra.de/patches> and
<https://github.com/Delphi79/Ultima-Online-OSI-Patch-Library>.

Each program here prints its usage with `-h`. Only one at a time can patch a
client.

## uortp

uortp lists the files that a patch changes, or changes them.

```
uortp [-iv] file.rtp
uortp -x [-T] [-iv] [-d dir] file.rtp

  -d dir   the client's directory, by default the current one
  -i       write names in lowercase
  -T       date the files as the patch says, in UTC
  -v       print dates and hashes, or what becomes of each file
  -x       apply the patch
```

For example:

```
$ uortp 1-25-37.rtp
client.exe        896000 ->   895488  (update, comp 39247)
verdata.mul        19332 ->    31506  (update, comp 2227)
$ uortp -xv -d ~/uo 1-25-37.rtp
  client.exe     [update] applied
  verdata.mul    [update] applied
```

A patch adds, deletes and updates files. An update fits one version of a
file, which uortp tells by size and hash. A file that is the new version
already stays as it is. So does one that is missing or another version:
uortp names it on standard error, goes on with the others and exits with
status 1.

A name means the file that has it in any case, as on Windows. A file that
changes gets the case that the patch has. Its new version is first written as
`file.tmp`, and then takes its place, also if that is a symbolic link. A link
to a folder is followed.

## uochain

uochain brings a client to any later version, by all the patches in between,
or saves the versions on the way.

```
uochain dir tree ...
uochain [-v] -V version dir tree ...
uochain [-v] -c outdir [-V version] dir tree ...
uochain [-v] -s outdir [-V version] dir tree ...

  -c outdir    save every client.exe as outdir/client_<version>.exe
  -s outdir    save what each patch changes as outdir/<version>/<file>
  -v           print what becomes of each file
  -V version   stop at this version, by default the last one in reach
```

dir is the directory of a client, and each tree is one with patches. Without
options, uochain lists the versions in reach. With `-V` alone it patches dir.
With `-c` and `-s` it only reads dir, and `-c` needs no more there than
`client.exe`.

For example, from The Second Age on:

```
$ uochain ~/t2a GOLD | head -n 2
1.25.35g   Win32_UO_Gold 1  GOLD/gold_win32_1-25-35g.rtp
1.25.35h   Win32_UO_Gold 2  GOLD/gold_win32_1-25-35h.rtp
$ uochain -V 2.0.8 ~/t2a GOLD
$ uochain -c clients ~/t2a GOLD AOS2D UOSA
```

The patches go by component and number, as their `.pat` files say, because
their names can mislead: 2.0.0e1 came after 2.0.0f and took it back. If two
trees have the same patch, the first one counts. The file `verinfo` in dir has
the numbers of the last patches, and uochain keeps it up to date. If it is
missing or does not agree with `client.exe`, the way starts with the patch
that made this `client.exe`.

A client can also change to another component, at the patch there that makes
or updates the same `client.exe`. Win32_AOS2D follows on 4.0.9b of
Win32_UO_Gold that way. A client that changes later gets no files from the
patches that it passes over.

A few patches leave their last steps to the client, which takes them when it
starts: the file `patpat.def` tells it to put a new `uopatch.exe` in place,
and which number `verinfo` gets. uochain does that itself.

A file that is missing or another version than the patches need stays as it
is. uochain names it at the end and exits with status 1. The patches of a
component end at one that is damaged or has lost its `.rtp` file, or at the one
after a gap, which starts from another `client.exe`. uochain names it as well.
If it is on the way to the version of `-V`, uochain changes nothing, even where
another component leads around it, since the client would lack files.

If uochain is interrupted, it goes on from there the next time, to the same
version or a later one. After a power cut, start again with a fresh copy of
dir: files of the last minute can be empty.

In this directory, `make test-trees` rebuilds every client from 1.25.35g to
7.0.24.2 out of the patches of the mirror, 2.8 GB. It needs curl and bsdtar.

## uopatch

uopatch brings a client up to date from a patch server, as the client's own
`uopatch.exe` did.

```
uopatch [-nv] [-p port] [-s host] [-V version] [dir]

  -n           only get the files, into dir/patch
  -p port      the port of the server
  -s host      the server
  -v           print what uopatch gets, and what becomes of each file
  -V version   stop at this version
```

dir is the directory of a client, by default the current one. Without `-s`
and `-p` the server is the one that the client's `Vercfg.cfg` names, or
`vercfg` before 4.0.0p, or else port 8888 of localhost.

uopatch tells the server the numbers in `verinfo` and gets the patches that
come after them. It applies each one when it has it, does what `patpat.def`
says, removes the patch and updates `verinfo`. If uopatch is interrupted, it
goes on from there the next time, to the same version or a later one. It stops
at a file that is missing or another version than the patch needs, as the
original does. uochain goes on with the others.

## uopatchsrv

uopatchsrv gives clients their patches, to the original `uopatch.exe` as to
uopatch.

```
uopatchsrv [-v] [-m text] [-p port] tree ...
uopatchsrv [-v] [-p port] -D text
uopatchsrv [-v] [-p port] -r host:port

  -D text        give no patches, only show the text
  -m text        show the text first
  -p port        listen on this port, by default 8888
  -r host:port   send the clients to another server
  -v             print the port and what each client asks for
```

Each tree is a directory of patches. For example:

```
$ uopatchsrv GOLD AOS2D UOML UOSA &
$ uopatch -s localhost ~/uo
```

A client gets the patches of the components in its `verinfo`, each in the
order of the numbers. If `patpat.def` sets a number that no patch has, the
list ends there, and the client gets the rest once it has started. Port 0
stands for any free port. The protocol is described in `proto.h`.

There can be 128 clients at a time, and each one can be silent for 10 minutes.
On a public server, a firewall should limit the connections of one address.

The original `uopatch.exe` needs a directory `patch` beside it, and takes the
server from `vercfg`, where it stands in a line such as `127.0.0.1 8888`. The
one that 4.0.0p brings takes it from `Vercfg.cfg`.

## The original library

`librtp.a` holds the code for other programs, with its functions in `rtp.h`
and `catalog.h`. It follows the disassembly of the client's `patchw32.dll`, and
the comments give the address of each original function. In this directory,
`make test-dll` applies the same patches with uortp and with that library, and
compares the files and their dates. It needs wine, the 32-bit gcc of mingw, curl
and bsdtar.

The library also makes 288 files of the patches 2.0.2 to 3.0.5e read-only.
uortp leaves the permissions of a file as they are.
