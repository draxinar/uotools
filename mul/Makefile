CC ?= cc
CFLAGS ?= -std=c99 -pedantic -Wall -Wextra -Werror -O2
LDFLAGS ?=

BIN = cliloc itemname itemres
LIB = ../lib/libuo.a
TESTS = $(BIN:=-test.sh)

.DELETE_ON_ERROR:

all: $(BIN)

$(BIN): %: %.o $(LIB)
	$(CC) $(LDFLAGS) -o $@ $< $(LIB)

%.o: %.c ../lib/cliloc.h ../lib/itemres.h ../lib/lines.h ../lib/tiledata.h \
		../lib/util.h
	$(CC) $(CFLAGS) -c -o $@ $<

# The makefile of the library knows whether it is up to date.
$(LIB): FORCE
	@$(MAKE) -s -C ../lib

clean:
	rm -f $(BIN:=.o) $(BIN)

test: $(TESTS)

$(TESTS): $(BIN)
	@./$@

.PHONY: all clean test FORCE $(TESTS)
