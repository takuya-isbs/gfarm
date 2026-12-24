#include <string.h>
#include <sys/types.h>

#include <gfarm/gfarm.h>

#include "patmatch.h"

#include "unit_test.h"

static void
match(void)
{
	static const struct {
		const char *pattern, *name;
		int flags, expected;
	} tests[] = {
		{ "abc", "abc", 0, 1 },
		{ "abc", "ab", 0, 0 },
		{ "abc", "abcd", 0, 0 },
		{ "abc", "Abc", 0, 0 },
		{ "", "", 0, 1 },
		{ "", "a", 0, 0 },

		{ "a?c", "abc", 0, 1 },
		{ "a?c", "ac", 0, 0 },
		{ "???", "abc", 0, 1 },
		{ "???", "abcd", 0, 0 },

		{ "*", "", 0, 1 },
		{ "*", "abc", 0, 1 },
		{ "a*", "a", 0, 1 },
		{ "a*", "ba", 0, 0 },
		{ "*c", "abc", 0, 1 },
		{ "*c", "abcd", 0, 0 },
		{ "a*c", "ac", 0, 1 },
		{ "a*c", "abbc", 0, 1 },
		{ "ab*ba", "aba", 0, 0 },	/* must not overlap */
		{ "*ab*ab*", "abab", 0, 1 },
		{ "*ab*ab*", "abb", 0, 0 },
		{ "*a*b*c", "xaxbxc", 0, 1 },
		{ "*a*b*c", "xbxaxc", 0, 0 },
		{ "a**b", "ab", 0, 1 },
		{ "*.[ch]", "a.c.h", 0, 1 },
		{ "user.*", "user.attr", 0, 1 },
		{ "user.*", "user", 0, 0 },

		{ "[abc]", "b", 0, 1 },
		{ "[abc]", "d", 0, 0 },
		{ "[abc]", "", 0, 0 },
		{ "[a-c]", "a", 0, 1 },
		{ "[a-c]", "c", 0, 1 },
		{ "[a-c]", "d", 0, 0 },
		{ "[a-c]", "-", 0, 0 },
		{ "[a-cx-z]", "y", 0, 1 },
		{ "[!a-c]", "d", 0, 1 },
		{ "[!a-c]", "b", 0, 0 },
		{ "[a!]", "!", 0, 1 },
		{ "[]a]", "]", 0, 1 },
		{ "[!]a]", "]", 0, 0 },
		{ "[!]a]", "b", 0, 1 },
		{ "[-a]", "-", 0, 1 },
		{ "[*]", "*", 0, 1 },
		{ "[*]", "a", 0, 0 },
		{ "x[a]y[!b]z", "xaycz", 0, 1 },
		{ "[\x80-\xff]", "\xc0", 0, 1 },
		{ "[a", "a", 0, 0 },	/* not closed */

		{ "\\*", "*", 0, 1 },
		{ "\\*", "a", 0, 0 },
		{ "a\\?b", "a?b", 0, 1 },
		{ "a\\?b", "axb", 0, 0 },
		{ "\\[a]", "[a]", 0, 1 },
		{ "\\[a]", "a", 0, 0 },
		{ "a\\\\b", "a\\b", 0, 1 },
		{ "*\\**", "a*b", 0, 1 },
		{ "*\\**", "ab", 0, 0 },
		{ "a\\", "a\\", 0, 1 },
		{ "\\?", "\\a", GFARM_PATTERN_NOESCAPE, 1 },
		{ "\\?", "?", GFARM_PATTERN_NOESCAPE, 0 },
		{ "\\*", "\\abc", GFARM_PATTERN_NOESCAPE, 1 },
		{ "\\ab*", "ab*", GFARM_PATTERN_NOESCAPE, 0 },
	};
	int i, r;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		r = gfarm_pattern_match(tests[i].pattern, tests[i].name,
		    tests[i].flags);
		UT_CHECK(r == tests[i].expected, "<%s> <%s> %d: %d",
		    tests[i].pattern, tests[i].name, tests[i].flags, r);
	}
}

static void
charset(void)
{
	static const struct {
		const char *pattern;
		int index;	/* just after '[' */
		int closed, end;
	} tests[] = {
		{ "[abc]d", 1, 1, 4 },
		{ "x[a-c]", 2, 1, 5 },
		{ "[]]", 1, 1, 2 },
		{ "[!]]", 1, 1, 3 },
		{ "[a]]", 1, 1, 2 },
		{ "[abc", 1, 0, 1 },
		{ "[", 1, 0, 1 },
		{ "[!", 1, 0, 1 },
		{ "[]", 1, 0, 1 },
		{ "[a-", 1, 0, 1 },
	};
	int i, r, end;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		end = -1;
		r = gfarm_pattern_charset_parse(tests[i].pattern,
		    tests[i].index, &end);
		UT_CHECK(r == tests[i].closed && end == tests[i].end,
		    "%s: %d, end %d", tests[i].pattern, r, end);
		r = gfarm_pattern_charset_parse(tests[i].pattern,
		    tests[i].index, NULL);
		UT_CHECK(r == tests[i].closed, "%s: %d", tests[i].pattern, r);
	}
}

int
main(void)
{
	match();
	charset();
	return (ut_result());
}
