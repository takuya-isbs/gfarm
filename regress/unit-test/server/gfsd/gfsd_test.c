#define main gfsd_main
#include "gfsd.c"
#undef main

#include "unit_test.h"

/* nothing is created, thus this has to be a directory which doesn't exist */
#define ROOT	"/nonexistent/spool"

static void
set_spool_roots(char *root1, char *root2)
{
	int i;

	gfarm_spool_root[0] = root1;
	gfarm_spool_root[1] = root2;
	gfarm_spool_root_num = root2 == NULL ? 1 : 2;
	gfarm_spool_root_len_max = 0;
	for (i = 0; i < gfarm_spool_root_num; i++) {
		gfarm_spool_root_len[i] = strlen(gfarm_spool_root[i]);
		if (gfarm_spool_root_len_max < gfarm_spool_root_len[i])
			gfarm_spool_root_len_max = gfarm_spool_root_len[i];
	}
}

static void
open_flags(void)
{
	static const struct {
		int flags, expected;
	} tests[] = {
		{ GFARM_FILE_RDONLY, O_RDONLY },
		{ GFARM_FILE_WRONLY, O_WRONLY },
		{ GFARM_FILE_RDWR, O_RDWR },
		{ GFARM_FILE_ACCMODE, -1 },
		{ GFARM_FILE_WRONLY|GFARM_FILE_TRUNC, O_WRONLY|O_TRUNC },
		{ GFARM_FILE_RDWR|GFARM_FILE_APPEND, O_RDWR|O_APPEND },
		{ GFARM_FILE_RDWR|GFARM_FILE_TRUNC|GFARM_FILE_APPEND,
		  O_RDWR|O_TRUNC|O_APPEND },
	};
	int i, r;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		r = gfs_open_flags_localize(tests[i].flags);
		UT_CHECK(r == tests[i].expected, "0x%x: 0x%x, not 0x%x",
		    tests[i].flags, r, tests[i].expected);
	}
}

static void
local_path(void)
{
	static const struct {
		gfarm_ino_t inum;
		gfarm_uint64_t gen;
		const char *path;
	} tests[] = {
		/* the example in the comment of gfsd_local_path2() */
		{ 0x0011223344556677ULL, 0x8899AABBCCDDEEFFULL,
		  "data/00112233/44/55/66/778899AABBCCDDEEFF" },
		{ 0, 0, "data/00000000/00/00/00/000000000000000000" },
		{ 2, 1, "data/00000000/00/00/00/020000000000000001" },
		{ 0x100, 0x100000000ULL,
		  "data/00000000/00/00/01/000000000100000000" },
		{ 0xffffffffffffffffULL, 0xffffffffffffffffULL,
		  "data/FFFFFFFF/FF/FF/FF/FFFFFFFFFFFFFFFFFF" },
	};
	const int n = GFARM_ARRAY_LENGTH(tests);
	char *p, *p2, *expected, *expected2;
	int i;

	for (i = 0; i < n; i++) {
		expected = gfsd_make_path(tests[i].path, "test");
		UT_CHECK(strncmp(expected, ROOT "/", sizeof(ROOT)) == 0 &&
		    strcmp(expected + sizeof(ROOT), tests[i].path) == 0,
		    "#%d: %s", i, expected);

		gfsd_local_path(tests[i].inum, tests[i].gen, "test", &p);
		UT_CHECK(strcmp(p, expected) == 0, "#%d: %s", i, p);
		UT_CHECK(strcmp(gfsd_skip_spool_root(p), tests[i].path) == 0,
		    "#%d: %s", i, gfsd_skip_spool_root(p));
		free(p);

		/* two paths at once. an inode number 0 means nothing */
		p = p2 = NULL;
		expected2 = gfsd_make_path(tests[n - 1 - i].path, "test");
		gfsd_local_path2(tests[i].inum, tests[i].gen, "test", &p,
		    tests[n - 1 - i].inum, tests[n - 1 - i].gen, "test2",
		    &p2);
		UT_CHECK(strcmp(p, expected) == 0, "#%d: %s", i, p);
		if (tests[n - 1 - i].inum == 0)
			UT_CHECK(p2 == NULL, "#%d: %s", i, p2);
		else
			UT_CHECK(p2 != NULL && strcmp(p2, expected2) == 0,
			    "#%d: %s", i, p2 == NULL ? "(null)" : p2);
		free(p);
		free(p2);
		free(expected);
		free(expected2);
	}

	p = gfsd_local_path_in_root_of(ROOT "/lost+found/file", 2, 1, "test");
	UT_CHECK(p != NULL && strcmp(p,
	    ROOT "/data/00000000/00/00/00/020000000000000001") == 0, "%s",
	    p == NULL ? "(null)" : p);
	free(p);
	p = gfsd_local_path_in_root_of("/other/file", 2, 1, "test");
	UT_CHECK(p == NULL, "%s", p);
}

static void
skip_spool_root(void)
{
	static const struct {
		const char *path;
		int skipped;
	} tests[] = {
		{ ROOT "/data/a", sizeof(ROOT) },
		{ ROOT "2/data/a", sizeof(ROOT "2") },
		{ ROOT "/", sizeof(ROOT) },
		/* not in the spool */
		{ ROOT, 0 },
		{ ROOT "3/data/a", 0 },
		{ "/nonexistent/data/a", 0 },
		{ "data/a", 0 },
		{ "", 0 },
	};
	char *p;
	int i;

	/* one is a prefix of another */
	set_spool_roots(ROOT, ROOT "2");
	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		p = gfsd_skip_spool_root((char *)tests[i].path);
		UT_CHECK(p == tests[i].path + tests[i].skipped, "<%s>: <%s>",
		    tests[i].path, p);
	}
}

int
main(void)
{
	gfarm_error_t e = gfarm_context_init();

	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s", gfarm_error_string(e));
	if (e != GFARM_ERR_NO_ERROR)
		return (ut_result());
	set_spool_roots(ROOT, NULL);
	open_flags();
	local_path();
	skip_spool_root();
	return (ut_result());
}
