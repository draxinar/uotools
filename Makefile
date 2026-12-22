SUBDIRS = wombat

all:
	@for d in $(SUBDIRS); do $(MAKE) -C $$d || exit; done

clean:
	@for d in $(SUBDIRS); do $(MAKE) -C $$d clean; done

test:
	@for d in $(SUBDIRS); do echo "=== $$d ==="; $(MAKE) -C $$d test || exit; done

.PHONY: all clean test
