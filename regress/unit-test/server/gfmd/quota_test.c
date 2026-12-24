#include "quota.c"

#include "unit_test.h"

#define NOW	1000
#define NONE	GFARM_QUOTA_INVALID

static const struct {
	const char *name;
	gfarm_off_t space, soft, hard;
	gfarm_time_t exceed, grace;
	gfarm_off_t size;
	int expected;
} space_tests[] = {
	{ "no limit", 50, NONE, NONE, NONE, NONE, 1000,
	  QUOTA_NOT_EXCEEDED },
	{ "just the hard limit", 50, NONE, 100, NONE, NONE, 50,
	  QUOTA_NOT_EXCEEDED },
	{ "over the hard limit", 50, NONE, 100, NONE, NONE, 51,
	  QUOTA_EXCEEDED_SPACE_HARD },
	{ "just the grace period", 50, 10, NONE, NOW - 100, 100, 1,
	  QUOTA_NOT_EXCEEDED },
	{ "over the grace period", 50, 10, NONE, NOW - 101, 100, 1,
	  QUOTA_EXCEEDED_SPACE_SOFT },
};

int
main(void)
{
	struct timeval now = { NOW, 0 };
	struct quota q;
	int i, result;

	for (i = 0; i < GFARM_ARRAY_LENGTH(space_tests); i++) {
		quota_data_init(&q);
		q.space = space_tests[i].space;
		q.space_soft = space_tests[i].soft;
		q.space_hard = space_tests[i].hard;
		q.space_exceed = space_tests[i].exceed;
		q.grace_period = space_tests[i].grace;

		result = is_exceeded(&now, &q, 1, 0, space_tests[i].size);
		UT_CHECK(result == space_tests[i].expected, "%s: %d",
		    space_tests[i].name, result);

		/* the limits are ignored until gfquotacheck is executed */
		q.space = QUOTA_NOT_CHECK_YET;
		result = is_exceeded(&now, &q, 1, 0, space_tests[i].size);
		UT_CHECK(result == QUOTA_NOT_EXCEEDED,
		    "%s, not checked yet: %d", space_tests[i].name, result);
	}
	return (ut_result());
}
