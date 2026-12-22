CC ?= cc
CFLAGS ?= -std=c99 -pedantic -Wall -Wextra -Werror -O2
LDFLAGS ?=

BIN = wombat
LIB = ../lib/libuo.a

SRC = bytecode.c main.c sdb.c source.c tokens.c util.c
HDR = ../lib/util.h wombat.h
OBJ = $(SRC:.c=.o)
FUZZFLAGS = -std=c99 -O1 -g -fsanitize=fuzzer,address,undefined \
	-fno-sanitize-recover=all
FUZZTIME = 60

.DELETE_ON_ERROR:

all: $(BIN)

$(BIN): $(OBJ) $(LIB)
	$(CC) $(LDFLAGS) -o $@ $(OBJ) $(LIB)

%.o: %.c $(HDR)
	$(CC) $(CFLAGS) -c -o $@ $<

# The makefile of the library knows whether it is up to date.
$(LIB): FORCE
	@$(MAKE) -s -C ../lib

clean:
	rm -f $(OBJ) $(BIN) $(BIN)-fuzz $(BIN)-fuzz.log

test: $(BIN)
	@./test.sh

# Run the fuzzer for FUZZTIME seconds. It leaves an input that fails in
# crash-*.
fuzz: fuzz.c $(SRC) $(HDR)
	clang $(FUZZFLAGS) -o $(BIN)-fuzz fuzz.c $(filter-out main.c,$(SRC)) \
		../lib/util.c
	@./$(BIN)-fuzz -max_total_time=$(FUZZTIME) -close_fd_mask=2 \
		>$(BIN)-fuzz.log 2>&1 || { tail -n 50 $(BIN)-fuzz.log; exit 1; }
	@echo ok $(BIN)-fuzz

.PHONY: all clean test fuzz FORCE
