CC ?= cc
CFLAGS ?= -std=c99 -pedantic -Wall -Wextra -Werror -O2
LDFLAGS ?=

BIN = decofill doorfill scriptfill signfill treefill
LIB = ../lib/libuo.a
TESTS = $(BIN:=-test.sh) teleporters-test.sh dynfill-test.sh dynmigrate-test.sh

.DELETE_ON_ERROR:

all: $(BIN)

$(BIN): %: %.o item.o $(LIB)
	$(CC) $(LDFLAGS) -o $@ $< item.o $(LIB)

%.o: %.c item.h $(wildcard ../lib/*.h)
	$(CC) $(CFLAGS) -c -o $@ $<

# The makefile of the library knows whether it is up to date.
$(LIB): FORCE
	@$(MAKE) -s -C ../lib

clean:
	rm -f $(BIN:=.o) $(BIN) item.o

test: $(TESTS)

# The suites of the scripts run make themselves, with flags of their own.
$(TESTS): others
	@MAKEFLAGS= ./$@

# The suites also use programs of other directories.
others: $(BIN)
	@$(MAKE) -s -C ../dynconv
	@$(MAKE) -s -C ../dynutil
	@$(MAKE) -s -C ../uopatch uortp

.PHONY: all clean test others FORCE $(TESTS)
