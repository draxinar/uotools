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

## The original library

`librtp.a` holds the code for other programs, with its functions in `rtp.h`.
It follows the disassembly of the client's `patchw32.dll`, and
the comments give the address of each original function. In this directory,
`make test-dll` applies the same patches with uortp and with that library, and
compares the files and their dates. It needs wine, the 32-bit gcc of mingw, curl
and bsdtar.

The library also makes 288 files of the patches 2.0.2 to 3.0.5e read-only.
uortp leaves the permissions of a file as they are.
