#define main gfedquota_main
#include "gfedquota.c"
#undef main

#include "unit_test.h"

int
main(void)
{
	static const struct {
		const char *text;
		gfarm_int64_t expected;
	} tests[] = {
		{ "0", 0 },
		{ "1", 1 },
		{ "010", 10 },	/* decimal */
		{ "4294967296", (gfarm_int64_t)1 << 32 },
		{ "9223372036854775807", GFARM_INT64_MAX },
		{ "disable", GFARM_QUOTA_INVALID },
		{ "-1", GFARM_QUOTA_INVALID },
		/* invalid values are ignored */
		{ "-2", GFARM_QUOTA_NOT_UPDATE },
		{ "-100", GFARM_QUOTA_NOT_UPDATE },
		{ "10k", GFARM_QUOTA_NOT_UPDATE },
		{ "1.5", GFARM_QUOTA_NOT_UPDATE },
		{ "abc", GFARM_QUOTA_NOT_UPDATE },
		{ "Disable", GFARM_QUOTA_NOT_UPDATE },
		{ "-1x", GFARM_QUOTA_NOT_UPDATE },
	};
	gfarm_int64_t r;
	int i;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		r = convert_value(tests[i].text);
		UT_CHECK(r == tests[i].expected, "<%s>: %lld", tests[i].text,
		    (long long)r);
	}
	return (ut_result());
}
