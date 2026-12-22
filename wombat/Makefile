CC ?= cc
CFLAGS ?= -std=c99 -pedantic -Wall -Wextra -Werror -O2
LDFLAGS ?=

BIN = wombat

SRC = main.c sdb.c wombat.c
HDR = wombat.h
OBJ = $(SRC:.c=.o)

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(LDFLAGS) -o $@ $(OBJ)

%.o: %.c $(HDR)
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(OBJ) $(BIN)

test: $(BIN)
	@./test.sh

.PHONY: all clean test
