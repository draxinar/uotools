SUBDIRS = lib decrypt dynconv dynfill dynutil mapimg mul runuo scripts uopatch wombat

# Build every tool.
all:
	@for d in $(SUBDIRS); do $(MAKE) -C $$d || exit; done

clean:
	@for d in $(SUBDIRS); do $(MAKE) -C $$d clean; done

# Run every suite.
test:
	@for d in $(SUBDIRS); do $(MAKE) --no-print-directory -C $$d test || exit; done

# Run every suite with the address, leak and undefined behavior sanitizers.
test-asan: clean
	trap '$(MAKE) clean' EXIT; trap 'exit 1' HUP INT TERM; \
	$(MAKE) test CC=gcc \
		CFLAGS='$(SANFLAGS) $(ASAN) -fno-sanitize-recover=all' \
		LDFLAGS='$(ASAN)'

# Run every suite with the memory sanitizer, which only clang has.
test-msan: clean
	trap '$(MAKE) clean' EXIT; trap 'exit 1' HUP INT TERM; \
	$(MAKE) test CC=clang CFLAGS='$(SANFLAGS) $(MSAN)' LDFLAGS='$(MSAN)'

# Fuzz the readers of every directory in FUZZDIRS.
fuzz:
	@for d in $(FUZZDIRS); do $(MAKE) --no-print-directory -C $$d fuzz || exit; done

FUZZDIRS = lib uopatch wombat

SANFLAGS = -std=c99 -O1 -g -fno-omit-frame-pointer
ASAN = -fsanitize=address,undefined
MSAN = -fsanitize=memory

# Check the C files as .clang-tidy says, and the scripts with shellcheck.
# rtpatch.c is for Windows.
tidy:
	clang-tidy --quiet $(filter-out uopatch/rtpatch.c,$(wildcard */*.c)) -- -std=c99
	shellcheck $(wildcard */*.sh)

.PHONY: all clean test test-asan test-msan fuzz tidy
