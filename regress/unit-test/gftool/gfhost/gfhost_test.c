#define main gfhost_main
#include "gfhost.c"
#undef main

#include "unit_test.h"

static void
names(void)
{
	static const struct {
		const char *name;
		/* the index of the first invalid character. -1: valid */
		int architecture, hostname;
	} tests[] = {
		{ "host1", -1, -1 },
		{ "x86_64-ubuntu24.04-linux", -1, 3 },
		{ "host-1.example.com", -1, -1 },
		{ "a b", 1, 1 },
		{ "/a", 0, 0 },
		{ "host:600", 4, 4 },
		{ "abc\n", 3, 3 },
		{ "\xe3\x81\x82", 0, 0 },	/* UTF-8 */
	};
	char *name, *p;
	int i, r;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		name = (char *)tests[i].name;
		p = validate_architecture(name);
		r = p == NULL ? -1 : (int)(p - name);
		UT_CHECK(r == tests[i].architecture, "architecture %s: %d",
		    name, r);
		p = validate_hostname(name);
		r = p == NULL ? -1 : (int)(p - name);
		UT_CHECK(r == tests[i].hostname, "hostname %s: %d", name, r);
	}
}

static void
numbers(void)
{
	static const struct {
		const char *line;
		gfarm_error_t error;
		long value;
		const char *rest;
	} tests[] = {
		{ "600", GFARM_ERR_NO_ERROR, 600, "" },
		{ " \t600 0 alias", GFARM_ERR_NO_ERROR, 600, "0 alias" },
		{ "600\t0", GFARM_ERR_NO_ERROR, 600, "0" },
		{ "-1 a", GFARM_ERR_NO_ERROR, -1, "a" },
		{ "0x10", GFARM_ERR_NO_ERROR, 16, "" },
		{ "", GFARM_ERR_INVALID_ARGUMENT, 0, NULL },
		{ "  ", GFARM_ERR_INVALID_ARGUMENT, 0, NULL },
		{ "abc", GFARM_ERR_INVALID_ARGUMENT, 0, NULL },
		{ "12a 3", GFARM_ERR_INVALID_ARGUMENT, 0, NULL },
		{ "99999999999999999999", GFARM_ERR_INVALID_ARGUMENT, 0,
		  NULL },
		{ "-99999999999999999999", GFARM_ERR_INVALID_ARGUMENT, 0,
		  NULL },
	};
	char buf[100], *p;
	long value;
	gfarm_error_t e;
	int i;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		snprintf(buf, sizeof(buf), "%s", tests[i].line);
		p = buf;
		value = 0;
		e = parse_string_long(&p, 1, "test", &value);
		UT_CHECK(e == tests[i].error, "<%s>: %s", tests[i].line,
		    gfarm_error_string(e));
		if (e != GFARM_ERR_NO_ERROR)
			continue;
		UT_CHECK(value == tests[i].value, "<%s>: %ld", tests[i].line,
		    value);
		UT_CHECK(tests[i].rest != NULL &&
		    strcmp(p, tests[i].rest) == 0, "<%s>: rest <%s>",
		    tests[i].line, p);
	}
}

/*
 * wrong lines of the input of "gfhost -R".
 * correct lines are not tested, because these are sent to gfmd.
 */
static void
wrong_lines(void)
{
	static const char *const tests[] = {
		"",
		"arch",
		"arch 1",
		"arch 1 host",
		"arch 1 host 600",
		"arch x host 600 0",
		"arch 1 host x 0",
		"arch 1 host 600 x",
		"arch/ 1 host 600 0",
		"arch 1 host_ 600 0",
		"arch 1 host 600 0 alias_",
		"arch 1 host 600 0 alias1 alias_",
	};
	char buf[100];
	gfarm_error_t e;
	int i;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		snprintf(buf, sizeof(buf), "%s", tests[i]);
		e = add_line(buf, 1);
		UT_CHECK(e == GFARM_ERR_INVALID_ARGUMENT, "<%s>: %s",
		    tests[i], gfarm_error_string(e));
	}
}

int
main(void)
{
	names();
	numbers();
	wrong_lines();
	return (ut_result());
}
