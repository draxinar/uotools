#  UO Tools

Tools for working with Ultima Online data formats.

## Tools

- [wombat](wombat/) - encoder/decoder for Wombat scripting language

## Build

```
make
```

## Test

```
make test
```

The suites read real game data. `scripts/testdata.sh` downloads it into
`testdata/` on the first run and keeps it there.

`make test-asan` and `make test-msan` run the suites with the sanitizers of
gcc and clang. `make tidy` runs clang-tidy and shellcheck.
