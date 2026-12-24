#define main gfncopy_main
#include "gfncopy.c"
#undef main

#include "unit_test.h"

static void
numbers(void)
{
	static const struct {
		const char *text;
		int expected;
	} tests[] = {
		{ "0", 1 }, { "12", 1 }, { "-1", 1 },
		{ "a", 0 }, { "1a", 0 }, { "1.5", 0 }, { "--1", 0 },
		{ "1-", 0 }, { "+1", 0 }, { " 1", 0 },
	};
	int i, r;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		r = is_number(tests[i].text);
		UT_CHECK(r == tests[i].expected, "<%s>: %d", tests[i].text,
		    r);
	}
}

/* remove blanks around the number, and leave invalid characters */
static void
digits(void)
{
	static const struct {
		const char *in;
		int size;	/* of the output buffer */
		const char *expected;
	} tests[] = {
		{ "3", 10, "3" },
		{ " \t3\t ", 10, "3" },
		{ "3x", 10, "3x" },
		{ "x3", 10, "x3" },
		{ "", 10, "" },
		/* the result is truncated, and terminated */
		{ "12345", 6, "12345" },
		{ "12345", 5, "1234" },
		{ "abcde", 5, "abcd" },
		{ "12abc", 4, "12a" },
		{ "12345", 1, "" },
	};
	char out[11];
	int i;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		memset(out, '!', sizeof(out));
		translate_digit(out, tests[i].size, tests[i].in);
		UT_CHECK(memchr(out, '\0', tests[i].size) != NULL &&
		    strcmp(out, tests[i].expected) == 0, "<%s>: <%.*s>",
		    tests[i].in, (int)sizeof(out), out);
		UT_CHECK(out[tests[i].size] == '!', "<%s>: overrun",
		    tests[i].in);
	}
}

/* the larger one of gfarm.ncopy and the total of gfarm.replicainfo */
static void
desired_number(void)
{
	static const struct {
		int ncopy;
		const char *repattr;
		int expected;
	} tests[] = {
		{ 2, NULL, 2 },
		{ 0, "g1:3", 3 },
		{ 0, "g1:3,g2:1", 4 },
		{ 4, "g1:3,g2:2", 5 },
		{ 6, "g1:3,g2:2", 6 },
		{ 2, "invalid", 2 },
	};
	int i, r;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		r = max_ncopy_repattr(tests[i].ncopy, tests[i].repattr);
		UT_CHECK(r == tests[i].expected, "%d, %s: %d",
		    tests[i].ncopy,
		    tests[i].repattr == NULL ? "none" : tests[i].repattr, r);
	}
}

int
main(void)
{
	numbers();
	digits();
	desired_number();
	return (ut_result());
}
