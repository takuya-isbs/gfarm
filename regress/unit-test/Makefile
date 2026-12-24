# Unit tests which need neither installation of Gfarm nor any daemon.
#
#	$ make test-unit
#
# This can be used without configuring the source tree beforehand,
# because this configures and builds what is necessary in $(BUILDDIR).
#
# to use AddressSanitizer:
#	$ make test-unit BUILDDIR=build-asan \
#		CONFIGURE_OPTS='CFLAGS="-g -O1 -Wall -fsanitize=address"'
#
# to use ThreadSanitizer ("setarch -R" may be necessary, because it may not
# work with the address space randomization):
#	$ setarch -R make test-unit BUILDDIR=build-tsan \
#		CONFIGURE_OPTS='CFLAGS="-g -O1 -Wall -fsanitize=thread"'

UT_SRCDIR := $(CURDIR)
TOP_SRCDIR := $(abspath $(UT_SRCDIR)/../..)
BUILDDIR = build-$(shell $(TOP_SRCDIR)/gftool/config-gfarm/gfarm.arch.guess)
CONFIGURE_OPTS =

# directories which have to be built before the tests, in this order
BUILD_SUBDIRS = include/gfarm lib server gftool/gfrep gftool/gfprep \
	gftool/gfjournal gftool/gfpath

all: test-unit

$(BUILDDIR)/Makefile:
	mkdir -p $(BUILDDIR)
	cd $(BUILDDIR) && $(TOP_SRCDIR)/configure \
		--disable-check-python-mod $(CONFIGURE_OPTS) \
		> configure.log 2>&1 || { cat configure.log; exit 1; }

build: $(BUILDDIR)/Makefile
	@for d in $(BUILD_SUBDIRS); do \
		mkdir -p $(BUILDDIR)/$$d && \
		( cd $(BUILDDIR)/$$d && \
		  MAKE="$(MAKE)" sh $(TOP_SRCDIR)/makes/make.sh all ) \
			> $(BUILDDIR)/build.log 2>&1 || \
		{ cat $(BUILDDIR)/build.log; exit 1; }; \
	done

test-unit: build
	@mkdir -p $(BUILDDIR)/regress/unit-test
	@$(MAKE) -C $(BUILDDIR)/regress/unit-test -f $(UT_SRCDIR)/tests.mk \
		top_srcdir=$(TOP_SRCDIR) srcdir=$(UT_SRCDIR) test-unit

clean:
	rm -rf $(BUILDDIR)

.PHONY: all build test-unit clean
