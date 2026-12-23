CC ?= cc
AR ?= ar
CFLAGS ?= -std=c99 -pedantic -Wall -Wextra -Werror -O2

LIB = libuo.a
SRC = cliloc.c ground.c itemres.c lines.c map.c ref.c region.c save.c \
	statics.c tiledata.c util.c
HDR = cliloc.h ground.h itemres.h lines.h map.h ref.h region.h save.h \
	statics.h tiledata.h util.h
OBJ = $(SRC:.c=.o)
FUZZFLAGS = -std=c99 -O1 -g -fsanitize=fuzzer,address,undefined \
	-fno-sanitize-recover=all
FUZZTIME = 60

.DELETE_ON_ERROR:

all: $(LIB)

$(LIB): $(OBJ)
	$(AR) rcs $@ $(OBJ)

%.o: %.c $(HDR)
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(OBJ) $(LIB) lib-fuzz*

# The suites of the tools test the library.
test: all

# Run the fuzzer for FUZZTIME seconds, from a small save as text and in files
# on. It leaves an input that fails in crash-*.
fuzz: fuzz.c $(SRC) $(HDR)
	clang $(FUZZFLAGS) -o lib-fuzz fuzz.c $(SRC)
	printf '%s\n' 'total 3' 'block 1' '@=D' id=7 '	a' \
		'wom_var=lis a 2 obj 1 loc 1 2 3' 'followObjs=1 2 3' \
		'wom_scr=a 2 obj b 1 lis c 1 ust 61' end >lib-fuzz.text
	printf '\1\0\0\0\0\16\0\0\0\0\0\0\0@=D\0id=7\0\0end\0' >lib-fuzz.files
	@./lib-fuzz -max_total_time=$(FUZZTIME) -close_fd_mask=2 \
		-seed_inputs=lib-fuzz.text,lib-fuzz.files \
		>lib-fuzz.log 2>&1 || { tail -n 50 lib-fuzz.log; exit 1; }
	@echo ok lib-fuzz

.PHONY: all clean test fuzz
