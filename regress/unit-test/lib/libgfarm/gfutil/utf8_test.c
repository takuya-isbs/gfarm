#include <stddef.h>
#include <string.h>
#include <sys/types.h>

#include <gfarm/gfarm.h>

#include "gfutil.h"

#include "unit_test.h"

/* see RFC 3629 for the valid sequences */

static const char *valid_strings[] = {
	"", "\x01", "\x7f", "\xc2\x80", "\xdf\xbf", "\xe0\xa0\x80",
	"\xef\xbf\xbf", "\xf0\x90\x80\x80", "\xf4\x8f\xbf\xbf",
	"\x01\xc2\x80\xe0\xa0\x80\xf0\x90\x80\x80\x01", "\xed\x9f\xbf",
	"\xee\x80\x80",
};

static const char *invalid_strings[] = {
	"\x80", "\x80\xbf", "\x80\xbf\xbf", "\x80\xbf\xbf\xbf", "\xbf",
	"\xbf\xbf", "\xbf\xbf\xbf", "\xbf\xbf\xbf\xbf", "\xc0", "\xdf",
	"\xc0\x7f", "\xc0\xc0", "\xdf\x7f", "\xdf\xc0", "\xc0\xbf", "\xe0",
	"\xef", "\xe0\x80", "\xe0\xbf", "\xef\x80", "\xef\xbf",
	"\xe0\x7f\x80", "\xe0\x7f\xbf", "\xe0\xc0\x80", "\xe0\xc0\xbf",
	"\xef\x7f\x80", "\xef\x7f\xbf", "\xef\xc0\x80", "\xef\xc0\xbf",
	"\xe0\x80\x7f", "\xe0\x80\xc0", "\xe0\xbf\x7f", "\xe0\xbf\xc0",
	"\xef\x80\x7f", "\xef\x80\xc0", "\xef\xbf\x7f", "\xef\xbf\xc0",
	"\xe0\x9f\xbf", "\xf0", "\xf7", "\xf0\x80", "\xf0\xbf", "\xf7\x80",
	"\xf7\xbf", "\xf0\x80\x80", "\xf0\xbf\xbf", "\xf7\x80\x80",
	"\xf7\xbf\xbf", "\xf0\x7f\x80\x80", "\xf0\x7f\xbf\xbf",
	"\xf0\xc0\x80\x80", "\xf0\xc0\xbf\xbf", "\xf7\x7f\x80\x80",
	"\xf7\x7f\xbf\xbf", "\xf7\xc0\x80\x80", "\xf7\xc0\xbf\xbf",
	"\xf0\x80\x7f\x80", "\xf0\x80\xc0\xbf", "\xf0\xbf\x7f\x80",
	"\xf0\xbf\xc0\xbf", "\xf7\x80\x7f\x80", "\xf7\x80\xc0\xbf",
	"\xf7\xbf\x7f\x80", "\xf7\xbf\xc0\xbf", "\xf0\x80\x80\x7f",
	"\xf0\x80\x80\xc0", "\xf0\xbf\xbf\x7f", "\xf0\xbf\xbf\xc0",
	"\xf7\x80\x80\x7f", "\xf7\x80\x80\xc0", "\xf7\xbf\xbf\x7f",
	"\xf7\xbf\xbf\xc0", "\xf0\x8f\xbf\xbf", "\xf4\x90\x80\x80", "\xf8",
	"\xf8\xbf", "\xf8\xbf\xbf", "\xf8\xbf\xbf\xbf",
	"\xf8\xbf\xbf\xbf\xbf", "\xfb", "\xfb\xbf", "\xfb\xbf\xbf",
	"\xfb\xbf\xbf\xbf", "\xfb\xbf\xbf\xbf\xbf", "\xfc", "\xfc\xbf",
	"\xfc\xbf\xbf", "\xfc\xbf\xbf\xbf", "\xfc\xbf\xbf\xbf\xbf",
	"\xfc\xbf\xbf\xbf\xbf\xbf", "\xfd", "\xfd\xbf", "\xfd\xbf\xbf",
	"\xfd\xbf\xbf\xbf", "\xfd\xbf\xbf\xbf\xbf",
	"\xfd\xbf\xbf\xbf\xbf\xbf", "\xfe", "\xfe\xbf", "\xfe\xbf\xbf",
	"\xfe\xbf\xbf\xbf", "\xfe\xbf\xbf\xbf\xbf",
	"\xfe\xbf\xbf\xbf\xbf\xbf", "\xfe\xbf\xbf\xbf\xbf\xbf\xbf", "\xff",
	"\xff\xbf", "\xff\xbf\xbf", "\xff\xbf\xbf\xbf",
	"\xff\xbf\xbf\xbf\xbf", "\xff\xbf\xbf\xbf\xbf\xbf",
	"\xff\xbf\xbf\xbf\xbf\xbf\xbf", "\xff\xbf\xbf\xbf\xbf\xbf\xbf\xbf",
	"\xed\xa0\xa0", "\xed\xbf\xbf",
	/* the first surrogate, U+D800 */
	"\xed\xa0\x80",
	/* an invalid byte after valid characters */
	"abc\x80", "\xe0\xa0\x80\xc2",
	/* a valid character after an invalid byte */
	"\x80""abc",
};

/* the length has priority over '\0' */
static const struct {
	const char *sequences;
	size_t len;
	int valid;
} length_tests[] = {
	{ "\xff", 0, 1 },
	{ "a\0b", 3, 1 },
	{ "a\0\xff", 3, 0 },
	{ "a\0\xff", 2, 1 },
	/* cut off in the middle of a character */
	{ "\xc2\x80", 2, 1 },
	{ "\xc2\x80", 1, 0 },
	{ "\xe0\xa0\x80", 3, 1 },
	{ "\xe0\xa0\x80", 2, 0 },
	{ "\xf0\x90\x80\x80", 4, 1 },
	{ "\xf0\x90\x80\x80", 3, 0 },
};

static size_t
encode(unsigned long c, char *buf)
{
	if (c < 0x80) {
		buf[0] = c;
		return (1);
	} else if (c < 0x800) {
		buf[0] = 0xc0 | c >> 6;
		buf[1] = 0x80 | (c & 0x3f);
		return (2);
	} else if (c < 0x10000) {
		buf[0] = 0xe0 | c >> 12;
		buf[1] = 0x80 | (c >> 6 & 0x3f);
		buf[2] = 0x80 | (c & 0x3f);
		return (3);
	}
	buf[0] = 0xf0 | c >> 18;
	buf[1] = 0x80 | (c >> 12 & 0x3f);
	buf[2] = 0x80 | (c >> 6 & 0x3f);
	buf[3] = 0x80 | (c & 0x3f);
	return (4);
}

/* every code point is valid, except surrogates and ones over U+10FFFF */
static void
all_code_points(void)
{
	unsigned long c, wrong = 0, first_wrong = 0;
	int valid;
	char buf[4];

	for (c = 0; c < 0x200000; c++) {
		valid = c <= 0x10ffff && !(0xd800 <= c && c <= 0xdfff);
		if (gfarm_utf8_validate_sequences(buf, encode(c, buf))
		    != valid && wrong++ == 0)
			first_wrong = c;
	}
	UT_CHECK(wrong == 0, "%lu code points, the first one is U+%04lX",
	    wrong, first_wrong);
}

int
main(void)
{
	int i, result;

	for (i = 0; i < GFARM_ARRAY_LENGTH(valid_strings); i++)
		UT_CHECK(gfarm_utf8_validate_string(valid_strings[i]) == 1,
		    "valid_strings[%d]", i);
	for (i = 0; i < GFARM_ARRAY_LENGTH(invalid_strings); i++)
		UT_CHECK(gfarm_utf8_validate_string(invalid_strings[i]) == 0,
		    "invalid_strings[%d]", i);
	for (i = 0; i < GFARM_ARRAY_LENGTH(length_tests); i++) {
		result = gfarm_utf8_validate_sequences(
		    length_tests[i].sequences, length_tests[i].len);
		UT_CHECK(result == length_tests[i].valid,
		    "length_tests[%d]: %d", i, result);
	}
	all_code_points();
	return (ut_result());
}
