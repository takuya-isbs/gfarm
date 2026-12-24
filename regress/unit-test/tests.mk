# This is invoked by Makefile in the build tree. GNU make is necessary.

top_builddir = ../..
top_srcdir = $(top_builddir)
srcdir = .

default: test-unit

include $(top_srcdir)/makes/var.mk
include $(top_srcdir)/server/gfmd/Makefile.inc

# to add a test, add its name here, and its objects to "objects" below.
TESTS = \
	lib/libgfarm/gfutil/hash_test \
	lib/libgfarm/gfutil/id_table_test \
	lib/libgfarm/gfutil/lru_cache_test \
	lib/libgfarm/gfutil/timeval_test \
	lib/libgfarm/gfutil/utf8_test \
	lib/libgfarm/gfarm/liberror_test \
	lib/libgfarm/gfarm/path_dir_test \
	lib/libgfarm/gfarm/config_test \
	lib/libgfarm/gfarm/conn_cache_test \
	lib/libgfarm/gfarm/humanize_number_test \
	lib/libgfarm/gfarm/hostspec_test \
	lib/libgfarm/gfarm/gfp_xdr_test \
	lib/libgfarm/gfarm/iobuffer_test \
	lib/libgfarm/gfarm/patmatch_test \
	server/gfmd/dir_test \
	server/gfmd/host_test \
	server/gfmd/inum_string_list_test \
	server/gfmd/quota_dir_test \
	server/gfmd/uint64_map_test \
	server/gfmd/user_test \
	server/gfmd/quota_test \
	server/gfmd/inode_test \
	server/gfsd/gfsd_test \
	server/gfsd/write_verify_test \
	gftool/gfhost/gfhost_test \
	gftool/gfncopy/gfncopy_test \
	gftool/gfquota/gfedquota_test \
	gftool/gfprep/gfprep_test \
	gftool/gfprep/gfurl_test \
	gftool/gfpconcat/pconcat_test \
	gftool/gfsetfacl/gfsetfacl_test

# tests of commands, which are shell scripts named *.sh.
# commands have to be added to BUILD_SUBDIRS in Makefile.
SH_TESTS = \
	gftool/gfjournal/gfjournal_test \
	gftool/gfpath/gfpath_test \
	gftool/gfptar/flake8_test \
	gftool/gfptar/gfptar_test

PYTHON = python3

GFSD_SRCDIR = $(top_srcdir)/server/gfsd
GFSD_BUILDDIR = $(top_builddir)/server/gfsd
GFPREP_SRCDIR = $(top_srcdir)/gftool/gfprep
GFPREP_BUILDDIR = $(top_builddir)/gftool/gfprep
GFREP_SRCDIR = $(top_srcdir)/gftool/gfrep
GFREP_BUILDDIR = $(top_builddir)/gftool/gfrep

UT_CFLAGS = $(pthread_includes) $(COMMON_CFLAGS) $(TEST_INCLUDES) \
	-I$(srcdir) -I$(GFUTIL_SRCDIR) -I$(GFSL_SRCDIR) -I$(GFARMLIB_SRCDIR) \
	$(openssl_includes) $(metadb_client_includes) $(optional_cflags)
UT_LDLIBS = $(COMMON_LDFLAGS) $(GFARMLIB) $(LIBS)

# "host.h" exists in both libgfarm and gfmd, the latter has to be found first
server/gfmd/%.o: TEST_INCLUDES = -I$(GFMD_SRCDIR) \
	-DGFMD_CONFIG='"/nonexistent"'
server/gfsd/%.o: TEST_INCLUDES = -I$(GFSD_SRCDIR) \
	-DGFARM_DEFAULT_BINDIR='"/nonexistent"'
gftool/%.o: TEST_INCLUDES = -I$(top_srcdir)/gftool/gfpconcat \
	-I$(top_srcdir)/gftool/gfsetfacl -I$(GFPREP_SRCDIR) \
	-I$(GFREP_SRCDIR) -I$(top_srcdir)/gftool/gfhost \
	-I$(top_srcdir)/gftool/gfncopy \
	-I$(top_srcdir)/gftool/gfquota/gfedquota

# objects

# other modules refer to gfmd.c and gfsd.c, thus these are linked too,
# with their main() renamed.
LDAP_OBJS = $(GFMD_BUILDDIR)/db_ldap.lo
POSTGRESQL_OBJS = $(GFMD_BUILDDIR)/db_pgsql.lo
GFMD_OBJS = server/gfmd/gfmd_without_main.o $(GFMD_COMMON_OBJS) \
	$(GFMD_BUILDDIR)/db_journal.o $(GFMD_BUILDDIR)/fs.o \
	$(GFMD_BUILDDIR)/failover_notify.o $(GFMD_BUILDDIR)/auth_uid.o \
	$(ldap_objs) $(postgresql_objs) $(optional_objs)
GFSD_OBJS = server/gfsd/gfsd_without_main.o \
	$(GFSD_BUILDDIR)/loadavg.o $(GFSD_BUILDDIR)/statfs.o \
	$(GFSD_BUILDDIR)/spck.o $(GFSD_BUILDDIR)/write_verify.o
GFURL_OBJS = $(GFPREP_BUILDDIR)/gfurl.o $(GFPREP_BUILDDIR)/gfurl_local.o \
	$(GFPREP_BUILDDIR)/gfurl_gfarm.o $(GFPREP_BUILDDIR)/gfurl_hpss.o \
	$(GFPREP_BUILDDIR)/gfarm_cmd.o $(GFPREP_BUILDDIR)/gfmsg.o

# a module which is included by the test has to be excluded.
# server/gfmd/foo_test.c includes foo.c
GFMD_TESTS = $(filter server/gfmd/%,$(TESTS))
$(GFMD_TESTS): TEST_OBJS = server/gfmd/gfmd_setup.o $(filter-out \
	$(GFMD_BUILDDIR)/$(patsubst %_test,%.o,$(notdir $@)),$(GFMD_OBJS))
$(GFMD_TESTS): TEST_LDLIBS = $(metadb_client_libs)
server/gfsd/gfsd_test: TEST_OBJS = \
	$(filter-out server/gfsd/gfsd_without_main.o,$(GFSD_OBJS))
server/gfsd/write_verify_test: TEST_OBJS = \
	$(filter-out $(GFSD_BUILDDIR)/write_verify.o,$(GFSD_OBJS))
gftool/gfprep/gfprep_test: TEST_OBJS = $(GFURL_OBJS) \
	$(GFPREP_BUILDDIR)/gfarm_parallel.o \
	$(GFPREP_BUILDDIR)/gfarm_dirtree.o $(GFPREP_BUILDDIR)/gfarm_fifo.o \
	$(GFPREP_BUILDDIR)/gfarm_pfunc.o $(GFREP_BUILDDIR)/gfarm_list.o
gftool/gfprep/gfurl_test: TEST_OBJS = \
	$(filter-out $(GFPREP_BUILDDIR)/gfurl.o,$(GFURL_OBJS))
gftool/gfpconcat/pconcat_test: TEST_OBJS = $(GFURL_OBJS)

$(GFMD_TESTS): server/gfmd/gfmd_without_main.o server/gfmd/gfmd_setup.o
server/gfsd/write_verify_test: server/gfsd/gfsd_without_main.o

# always rebuild, because the tests depend on *.c files of the products
$(TESTS:=.o) server/gfmd/gfmd_setup.o: %.o: $(srcdir)/%.c FORCE
	@mkdir -p $(dir $@)
	$(CC) $(UT_CFLAGS) $(CPPFLAGS) -c -o $@ $<

server/gfmd/gfmd_without_main.o: $(GFMD_SRCDIR)/gfmd.c FORCE
	@mkdir -p $(dir $@)
	$(CC) $(UT_CFLAGS) $(CPPFLAGS) -Dmain=gfmd_main -c -o $@ $<

server/gfsd/gfsd_without_main.o: $(GFSD_SRCDIR)/gfsd.c FORCE
	@mkdir -p $(dir $@)
	$(CC) $(UT_CFLAGS) $(CPPFLAGS) -Dmain=gfsd_main -c -o $@ $<

$(TESTS): %: %.o
	$(LIBTOOL) --mode=link $(CCLD) $(UT_CFLAGS) $(LDFLAGS) -o $@ \
		$< $(TEST_OBJS) $(UT_LDLIBS) $(TEST_LDLIBS)

# run all tests even if some of them fail.
# exit status 77 means that the test is skipped.
# configuration files of the user are not used.
# temporary files, which only the test of gfptar creates, are put here too.
# some tests include *.c of libgfarm, thus the same variables exist in both
# the test and libgfarm. this isn't a problem of the products.
test-unit: $(TESTS)
	@mkdir -p $(dir $(SH_TESTS)) tmp
	@TMPDIR=`pwd`/tmp; HOME=$$TMPDIR; \
	GFARM_CONFIG_FILE=$(srcdir)/gfarm2.conf; \
	top_builddir=$(top_builddir); top_srcdir=$(top_srcdir); \
	srcdir=$(srcdir); PYTHON=$(PYTHON); \
	ASAN_OPTIONS="detect_odr_violation=0:$$ASAN_OPTIONS"; \
	export TMPDIR HOME GFARM_CONFIG_FILE ASAN_OPTIONS \
		top_builddir top_srcdir srcdir PYTHON; \
	total=0; failed=0; skipped=0; \
	run() { \
		t=$$1; shift; \
		total=`expr $$total + 1`; \
		"$$@" > $$t.log 2>&1; \
		case $$? in \
		0)	echo "PASS $$t: `tail -n 1 $$t.log`";; \
		77)	echo "SKIP $$t: `tail -n 1 $$t.log`"; \
			skipped=`expr $$skipped + 1`;; \
		*)	echo "FAIL $$t"; cat $$t.log; \
			failed=`expr $$failed + 1`;; \
		esac; \
	}; \
	for t in $(TESTS); do run $$t ./$$t; done; \
	for t in $(SH_TESTS); do run $$t sh $(srcdir)/$$t.sh; done; \
	echo "$$total tests, $$failed failed, $$skipped skipped"; \
	test $$failed -eq 0

FORCE:

.PHONY: default test-unit FORCE
