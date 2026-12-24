#include "gfurl.c"

#include "unit_test.h"

static const struct {
	const char *path, *name, *expected;
} combine_tests[] = {
	{ "/a",		"b",	"/a/b" },
	{ "/a/",	"b",	"/a/b" },
	{ "/a",		"",	"/a" },
	{ "/",		"b",	"/b" },
	{ "gfarm:/a",	"b",	"gfarm:/a/b" },
};

static const struct {
	const char *path, *dirname, *basename;
} split_tests[] = {
	{ "/a/b",	"/a",	"b" },
	{ "/a/b/",	"/a",	"b" },
	{ "/a",		"/",	"a" },
	{ "/",		"/",	"/" },
	{ "a",		".",	"a" },
};

static void
check_and_free(const char *func, const char *input,
	char *result, const char *expected)
{
	UT_CHECK(result != NULL && strcmp(result, expected) == 0,
	    "%s(\"%s\"): \"%s\", expected \"%s\"", func, input,
	    result == NULL ? "(null)" : result, expected);
	free(result);
}

int
main(void)
{
	int i;

	for (i = 0; i < GFARM_ARRAY_LENGTH(combine_tests); i++)
		check_and_free("combine", combine_tests[i].name,
		    gfurl_path_combine(combine_tests[i].path,
		    combine_tests[i].name), combine_tests[i].expected);
	for (i = 0; i < GFARM_ARRAY_LENGTH(split_tests); i++) {
		const char *path = split_tests[i].path;

		check_and_free("dirname", path,
		    gfurl_path_dirname(path), split_tests[i].dirname);
		check_and_free("basename", path,
		    gfurl_path_basename(path), split_tests[i].basename);
	}
	return (ut_result());
}
