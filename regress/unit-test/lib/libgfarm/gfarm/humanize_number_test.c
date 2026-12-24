#include <stddef.h>	/* gfarm.h needs this */

#include <gfarm/gfarm.h>

#include "humanize_number.h"
#include "liberror.h"

#include "unit_test.h"

static const struct {
	const char *input;
	gfarm_error_t error;
	gfarm_int64_t value;
} to_int64_tests[] = {
	{ "0",		GFARM_ERR_NO_ERROR,	0 },
	{ "-1",		GFARM_ERR_NO_ERROR,	-1 },
	{ "1k",		GFARM_ERR_NO_ERROR,	1024 },
	{ "1K",		GFARM_ERR_NO_ERROR,	1024 },
	{ "2M",		GFARM_ERR_NO_ERROR,	2 * 1024 * 1024 },
	{ "1T",		GFARM_ERR_NO_ERROR,	(gfarm_int64_t)1 << 40 },
	{ "",		GFARM_ERRMSG_INTEGER_EXPECTED, 0 },
	{ "k",		GFARM_ERRMSG_INTEGER_EXPECTED, 0 },
	{ "1x",		GFARM_ERRMSG_INVALID_CHARACTER, 0 },
	{ "1kk",	GFARM_ERRMSG_INVALID_CHARACTER, 0 },
};

int
main(void)
{
	int i;

	for (i = 0; i < GFARM_ARRAY_LENGTH(to_int64_tests); i++) {
		gfarm_int64_t v = 0;
		gfarm_error_t e = gfarm_humanize_number_to_int64(&v,
		    to_int64_tests[i].input);

		UT_CHECK(e == to_int64_tests[i].error, "\"%s\": %s",
		    to_int64_tests[i].input, gfarm_error_string(e));
		if (e == GFARM_ERR_NO_ERROR)
			UT_CHECK(v == to_int64_tests[i].value, "\"%s\": %lld",
			    to_int64_tests[i].input, (long long)v);
	}
	return (ut_result());
}
