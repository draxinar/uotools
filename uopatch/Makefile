CC ?= cc
AR ?= ar
CFLAGS ?= -std=c99 -pedantic -Wall -Wextra -Werror -O2
LDFLAGS ?=

BIN = uochain uopatch uopatchsrv uortp
LIB = librtp.a
TESTBIN = mkrtp serve
TESTS = uochain-test.sh uopatch-test.sh uopatchsrv-test.sh uortp-test.sh

LIBSRC = apply.c catalog.c diff.c huff.c rtp.c verinfo.c
SRC = $(LIBSRC) mkrtp.c patpat.c proto.c serve.c uochain.c uopatch.c \
	uopatchsrv.c uortp.c util.c
HDR = catalog.h pack.h patpat.h proto.h rtp.h util.h
LIBOBJ = $(LIBSRC:.c=.o)
OBJ = $(SRC:.c=.o)
FUZZFLAGS = -std=c99 -O1 -g -fsanitize=fuzzer,address,undefined \
	-fno-sanitize-recover=all
FUZZTIME = 60

.DELETE_ON_ERROR:

all: $(BIN)

$(BIN) $(TESTBIN): %: %.o util.o $(LIB)
	$(CC) $(LDFLAGS) -o $@ $(filter %.o,$^) $(LIB)

uochain uopatch uopatchsrv: patpat.o

uopatch uopatchsrv: proto.o

$(LIB): $(LIBOBJ)
	$(AR) rcs $@ $(LIBOBJ)

%.o: %.c $(HDR)
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(OBJ) $(LIB) $(BIN) $(TESTBIN) rtp-fuzz* rtpatch.exe

test: $(TESTS)

$(TESTS): $(BIN) $(TESTBIN)
	@./$@

# Rebuild every client from the patches of the mirror, 2.8 GB.
test-trees: $(BIN)
	@./trees-test.sh

# Compare uortp with the original library, under wine. DLL can name another
# patchw32.dll than version 7.00, DIR an installation of the client, and
# PATCHES those to apply to it in turn.
DLL = ../testdata/dll/Patchw32.dll
test-dll: $(BIN) $(TESTBIN) rtpatch.exe
	@./dlltest.sh $(DLL) $(DIR) $(PATCHES)

rtpatch.exe: rtpatch.c
	i686-w64-mingw32-gcc -std=c99 -O2 -o $@ rtpatch.c

# Run the fuzzer for FUZZTIME seconds, from two small patches on. It leaves
# an input that fails in crash-*.
fuzz: fuzz.c $(LIBSRC) $(HDR) mkrtp
	clang $(FUZZFLAGS) -o rtp-fuzz fuzz.c $(LIBSRC)
	./mkrtp a/b Makefile rtp.h c - rtp.h d rtp.h - >rtp-fuzz.short
	./mkrtp -l a/b Makefile rtp.h c - rtp.h d rtp.h - >rtp-fuzz.long
	@./rtp-fuzz -max_total_time=$(FUZZTIME) \
		-seed_inputs=rtp-fuzz.short,rtp-fuzz.long \
		>rtp-fuzz.log 2>&1 || { tail -n 50 rtp-fuzz.log; exit 1; }
	@echo ok rtp-fuzz

.PHONY: all clean test test-trees test-dll fuzz $(TESTS)
