CC ?= cc
CFLAGS ?= -std=c99 -pedantic -Wall -Wextra -Werror -O2
LDFLAGS ?=

BIN = mapimg
LIB = ../lib/libuo.a

.DELETE_ON_ERROR:

all: $(BIN)

$(BIN): $(BIN).o $(LIB)
	$(CC) $(LDFLAGS) -o $@ $(BIN).o $(LIB)

$(BIN).o: $(BIN).c ../lib/ground.h ../lib/itemres.h ../lib/lines.h \
		../lib/map.h ../lib/region.h ../lib/save.h ../lib/statics.h \
		../lib/tiledata.h ../lib/util.h
	$(CC) $(CFLAGS) -c -o $@ $(BIN).c

# The makefile of the library knows whether it is up to date.
$(LIB): FORCE
	@$(MAKE) -s -C ../lib

clean:
	rm -f $(BIN).o $(BIN)

test: $(BIN)
	@./test.sh

.PHONY: all clean test FORCE
