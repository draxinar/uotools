# UO Tools

[![CI](https://github.com/draxinar/uotools/actions/workflows/ci.yml/badge.svg)](https://github.com/draxinar/uotools/actions/workflows/ci.yml)

Tools for the data files of Ultima Online and of its 1998 demo server.
[ouo](https://github.com/draxinar/ouo) is that server in C, and
[rundir](https://github.com/draxinar/rundir) has its data.

- [decrypt](decrypt/): make a client send and receive plain data
- [dynconv](dynconv/): convert the saved world between its files and text
- [dynfill](dynfill/): make a world with all of Britannia
- [dynutil](dynutil/): change the world as text
- [mapimg](mapimg/): draw the map with its regions, resources and objects
- [mul](mul/): print files of the client and the server as text
- [runuo](runuo/): convert data of RunUO for the server
- [uopatch](uopatch/): apply, get and serve the patches of the client, and
  bring it to any version
- [wombat](wombat/): decode, encode and format Wombat scripts

## Build

The tools are written in C99 and bash, for Linux with GNU make.

```
make             build every tool in its directory
make test        run every suite
make test-asan   run them with the address and undefined behavior sanitizers
make test-msan   run them with the memory sanitizer
make fuzz        feed random files to the readers
make tidy        check the code with clang-tidy and shellcheck
```

The suites read real game files. `scripts/testdata.sh` downloads them, 0.4 GB,
with git, Git LFS and curl into `testdata/` on the first run and keeps them
there.

Some functions are copies of those in ouo, and their comments say which.
`scripts/sync.sh ouodir` lists what has changed there since.

## License

[MIT](LICENSE)
