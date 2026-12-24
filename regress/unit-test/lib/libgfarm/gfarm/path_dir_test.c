#include <stdlib.h>
#include <string.h>

#include <gfarm/gfarm.h>

#include "unit_test.h"

struct path_test {
	const char *path, *dir, *base;
};

static const struct path_test url_tests[] = {
	{ "gfarm://example:9999", "gfarm://example:9999", "" },
	{ "gfarm://example:9999/", "gfarm://example:9999", "" },
	{ "gfarm://example:9999/a", "gfarm://example:9999", "a" },
	{ "gfarm://example:9999/a/", "gfarm://example:9999", "" },
	{ "gfarm://example:9999/a/b", "gfarm://example:9999/a", "b" },
	{ "gfarm://example:9999/a//", "gfarm://example:9999", "" },
	{ "gfarm://example:9999/a//b", "gfarm://example:9999/a", "b" },
	{ "gfarm://example:9999//", "gfarm://example:9999", "" },
	{ "gfarm://example:9999//a", "gfarm://example:9999", "a" },
	{ "gfarm://example:9999//a/", "gfarm://example:9999", "" },
	{ "gfarm://example:9999//a/b", "gfarm://example:9999//a", "b" },
	{ "gfarm://example:9999//a//", "gfarm://example:9999", "" },
	{ "gfarm://example:9999//a//b", "gfarm://example:9999//a", "b" },
	{ "gfarm://example", "gfarm://example", "" },
	{ "gfarm://example/", "gfarm://example", "" },
	{ "gfarm://example/a", "gfarm://example", "a" },
	{ "gfarm://example/a/", "gfarm://example", "" },
	{ "gfarm://example/a/b", "gfarm://example/a", "b" },
	{ "gfarm://example/a//", "gfarm://example", "" },
	{ "gfarm://example/a//b", "gfarm://example/a", "b" },
	{ "gfarm://example//", "gfarm://example", "" },
	{ "gfarm://example//a", "gfarm://example", "a" },
	{ "gfarm://example//a/", "gfarm://example", "" },
	{ "gfarm://example//a/b", "gfarm://example//a", "b" },
	{ "gfarm://example//a//", "gfarm://example", "" },
	{ "gfarm://example//a//b", "gfarm://example//a", "b" },
	{ "gfarm://:9999", "gfarm://:9999", "" },
	{ "gfarm://:9999/", "gfarm://:9999", "" },
	{ "gfarm://:9999/a", "gfarm://:9999", "a" },
	{ "gfarm://:9999/a/", "gfarm://:9999", "" },
	{ "gfarm://:9999/a/b", "gfarm://:9999/a", "b" },
	{ "gfarm://:9999/a//", "gfarm://:9999", "" },
	{ "gfarm://:9999/a//b", "gfarm://:9999/a", "b" },
	{ "gfarm://:9999//", "gfarm://:9999", "" },
	{ "gfarm://:9999//a", "gfarm://:9999", "a" },
	{ "gfarm://:9999//a/", "gfarm://:9999", "" },
	{ "gfarm://:9999//a/b", "gfarm://:9999//a", "b" },
	{ "gfarm://:9999//a//", "gfarm://:9999", "" },
	{ "gfarm://:9999//a//b", "gfarm://:9999//a", "b" },
	{ "gfarm://", "gfarm://", "" },
	{ "gfarm:///", "gfarm://", "" },
	{ "gfarm:///a", "gfarm://", "a" },
	{ "gfarm:///a/", "gfarm://", "" },
	{ "gfarm:///a/b", "gfarm:///a", "b" },
	{ "gfarm:///a//", "gfarm://", "" },
	{ "gfarm:///a//b", "gfarm:///a", "b" },
	{ "gfarm:////", "gfarm://", "" },
	{ "gfarm:/", "gfarm:/", "" },
	{ "gfarm:/a", "gfarm:/", "a" },
	{ "gfarm:/a/", "gfarm:/", "" },
	{ "gfarm:/a/b", "gfarm:/a", "b" },
	{ "gfarm:/a//", "gfarm:/", "" },
	{ "gfarm:/a//b", "gfarm:/a", "b" },
	{ "gfarm:", "gfarm:", "" },
	{ "gfarm:example", "gfarm:", "example" },
	{ "gfarm:example/", "gfarm:", "" },
	{ "gfarm:example/a", "gfarm:example", "a" },
	{ "gfarm:example/a/", "gfarm:example", "" },
	{ "gfarm:example/a/b", "gfarm:example/a", "b" },
	{ "gfarm:example/a//", "gfarm:example", "" },
	{ "gfarm:example/a//b", "gfarm:example/a", "b" },
	{ "gfarm:example//", "gfarm:", "" },
	{ "gfarm:example//a", "gfarm:example", "a" },
	{ "gfarm:example//a/", "gfarm:example", "" },
	{ "gfarm:example//a/b", "gfarm:example//a", "b" },
	{ "gfarm:example//a//", "gfarm:example", "" },
	{ "gfarm:example//a//b", "gfarm:example//a", "b" },
	{ "/", "/", "" },
	{ "/a", "/", "a" },
	{ "/a/", "/", "" },
	{ "/a/b", "/a", "b" },
	{ "//", "/", "" },
	{ "//a", "/", "a" },
	{ "//a//", "/", "" },
	{ "//a//b", "//a", "b" },
	{ "", ".", "" },
	{ "a", ".", "a" },
	{ "a/", ".", "" },
	{ "a/b", "a", "b" },
	{ "a//", ".", "" },
	{ "a//b", "a", "b" },
};

/* a scheme is not special for the functions for paths */
static const struct path_test path_tests[] = {
	{ "/", "/", "" },
	{ "/a", "/", "a" },
	{ "/a/", "/", "" },
	{ "/a/b", "/a", "b" },
	{ "//", "/", "" },
	{ "//a", "/", "a" },
	{ "//a//", "/", "" },
	{ "//a//b", "//a", "b" },
	{ "", ".", "" },
	{ "a", ".", "a" },
	{ "a/", ".", "" },
	{ "a/b", "a", "b" },
	{ "a//", ".", "" },
	{ "a//b", "a", "b" },
	{ "gfarm:/a", "gfarm:", "a" },
	{ "gfarm:a", ".", "gfarm:a" },
};

static void
check(const char *func, const char *path, const char *result,
	const char *expected)
{
	UT_CHECK(result != NULL && strcmp(result, expected) == 0,
	    "%s(\"%s\"): \"%s\" is expected, but \"%s\"", func, path,
	    expected, result == NULL ? "(null)" : result);
}

int
main(void)
{
	int i;
	const struct path_test *t;
	char *dir;

	for (i = 0; i < GFARM_ARRAY_LENGTH(url_tests); i++) {
		t = &url_tests[i];
		dir = gfarm_url_dir(t->path);
		check("gfarm_url_dir", t->path, dir, t->dir);
		free(dir);
		check("gfarm_url_dir_skip", t->path,
		    gfarm_url_dir_skip(t->path), t->base);
	}
	for (i = 0; i < GFARM_ARRAY_LENGTH(path_tests); i++) {
		t = &path_tests[i];
		dir = gfarm_path_dir(t->path);
		check("gfarm_path_dir", t->path, dir, t->dir);
		free(dir);
		check("gfarm_path_dir_skip", t->path,
		    gfarm_path_dir_skip(t->path), t->base);
	}
	return (ut_result());
}
