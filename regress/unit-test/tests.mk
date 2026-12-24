# This is invoked by Makefile in the build tree. GNU make is necessary.

top_builddir = ../..
top_srcdir = $(top_builddir)
srcdir = .

default: test-unit

include $(top_srcdir)/makes/var.mk

# to add a test, add its name here.
TESTS = \
	lib/libgfarm/gfarm/humanize_number_test \
	lib/libgfarm/gfarm/hostspec_test \
	lib/libgfarm/gfarm/gfp_xdr_test

UT_CFLAGS = $(pthread_includes) $(COMMON_CFLAGS) \
	-I$(srcdir) -I$(GFUTIL_SRCDIR) -I$(GFSL_SRCDIR) -I$(GFARMLIB_SRCDIR) \
	$(openssl_includes) $(metadb_client_includes) $(optional_cflags)
UT_LDLIBS = $(COMMON_LDFLAGS) $(GFARMLIB) $(LIBS)

# always rebuild, because the tests depend on *.c files of the products
$(TESTS:=.o): %.o: $(srcdir)/%.c FORCE
	@mkdir -p $(dir $@)
	$(CC) $(UT_CFLAGS) $(CPPFLAGS) -c -o $@ $<

$(TESTS): %: %.o
	$(LIBTOOL) --mode=link $(CCLD) $(UT_CFLAGS) $(LDFLAGS) -o $@ \
		$< $(UT_LDLIBS)

# run all tests even if some of them fail.
test-unit: $(TESTS)
	@total=0; failed=0; \
	run() { \
		t=$$1; shift; \
		total=`expr $$total + 1`; \
		if "$$@" > $$t.log 2>&1; then \
			echo "PASS $$t: `tail -n 1 $$t.log`"; \
		else \
			echo "FAIL $$t"; cat $$t.log; \
			failed=`expr $$failed + 1`; \
		fi; \
	}; \
	for t in $(TESTS); do run $$t ./$$t; done; \
	echo "$$total tests, $$failed failed"; \
	test $$failed -eq 0

FORCE:

.PHONY: default test-unit FORCE
