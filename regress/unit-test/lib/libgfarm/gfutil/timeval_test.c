#include <sys/time.h>
#include <sys/types.h>

#include <gfarm/gfarm.h>

#include "gfutil.h"

#include "unit_test.h"

static void
compare(void)
{
	/* ascending order */
	static const struct timeval t[] = {
		{ -1, 0 }, { -1, 999999 }, { 0, 0 }, { 0, 1 }, { 0, 999999 },
		{ 1, 0 }, { 1, 1 }, { 2147483647, 0 },
	};
	int i, j, r;

	for (i = 0; i < GFARM_ARRAY_LENGTH(t); i++)
		for (j = 0; j < GFARM_ARRAY_LENGTH(t); j++) {
			r = gfarm_timeval_cmp(&t[i], &t[j]);
			UT_CHECK(r == (i > j) - (i < j), "#%d and #%d: %d", i,
			    j, r);
		}
}

static void
add_and_sub(void)
{
	static const struct {
		struct timeval t1, t2, sum;
	} tests[] = {
		{ { 1, 2 }, { 3, 4 }, { 4, 6 } },
		{ { 1, 500000 }, { 2, 499999 }, { 3, 999999 } },
		{ { 1, 500000 }, { 2, 500000 }, { 4, 0 } },
		{ { 1, 999999 }, { 2, 999999 }, { 4, 999998 } },
		{ { 0, 0 }, { 0, 0 }, { 0, 0 } },
	};
	struct timeval t;
	int i;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		t = tests[i].t1;
		gfarm_timeval_add(&t, &tests[i].t2);
		UT_CHECK(gfarm_timeval_cmp(&t, &tests[i].sum) == 0,
		    "add #%d: %ld.%06ld", i, (long)t.tv_sec, (long)t.tv_usec);
		t = tests[i].sum;
		gfarm_timeval_sub(&t, &tests[i].t2);
		UT_CHECK(gfarm_timeval_cmp(&t, &tests[i].t1) == 0,
		    "sub #%d: %ld.%06ld", i, (long)t.tv_sec, (long)t.tv_usec);
	}
}

static void
add_microsec(void)
{
	static const struct {
		struct timeval t;
		long microsec;
		struct timeval expected;
	} tests[] = {
		{ { 1, 2 }, 0, { 1, 2 } },
		{ { 1, 2 }, 999997, { 1, 999999 } },
		{ { 1, 2 }, 999998, { 2, 0 } },
		{ { 1, 2 }, 12345678, { 13, 345680 } },
		{ { 5, 2 }, -2, { 5, 0 } },
		{ { 5, 2 }, -3, { 4, 999999 } },
		{ { 5, 2 }, -2000003, { 2, 999999 } },
	};
	struct timeval t;
	int i;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		t = tests[i].t;
		gfarm_timeval_add_microsec(&t, tests[i].microsec);
		UT_CHECK(gfarm_timeval_cmp(&t, &tests[i].expected) == 0,
		    "#%d: %ld.%06ld", i, (long)t.tv_sec, (long)t.tv_usec);
	}
}

static void
expiration(void)
{
	struct timeval now, t;

	gettimeofday(&now, NULL);
	t = now;
	t.tv_sec -= 3600;
	UT_CHECK(gfarm_timeval_is_expired(&t), "an hour ago");
	t = now;
	t.tv_sec += 3600;
	UT_CHECK(!gfarm_timeval_is_expired(&t), "an hour later");
}

int
main(void)
{
	compare();
	add_and_sub();
	add_microsec();
	expiration();
	return (ut_result());
}
