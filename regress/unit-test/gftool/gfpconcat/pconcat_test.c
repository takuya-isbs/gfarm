#include "pconcat.c"

#include "unit_test.h"

struct range_pattern {
	int expect_pattern;
	off_t assigned_offset;
	off_t assigned_size;
	off_t part_offset;
	off_t part_size;
	off_t expect_offset;
	off_t expect_size;
};

static const struct range_pattern range_tests[] = {
	/* pattern, assigned offset, size, part offset, size, offset, size */
	{ 0, 10, 10, 0, 10, 0, 0 },	/* out of range */
	{ 1, 10, 10, 20, 10, 0, 0 },	/* out of range */
	{ 2, 10, 10, 5, 10, 10, 5 },	/* left assigned */
	{ 3, 10, 10, 15, 10, 15, 5 },	/* right assigned */
	{ 4, 10, 10, 11, 5, 11, 5 },	/* full part */
	{ 5, 10, 10, 5, 20, 10, 10 },	/* full assigned (1) */
	{ 6, 10, 10, 10, 11, 10, 10 },	/* full assigned (2) */

	/* boundary */
	{ 0, 1, 1, 0, 1, 0, 0 },
	{ 1, 1, 1, 2, 1, 0, 0 },
	{ 2, 1, 2, 0, 2, 1, 1 },
	{ 3, 1, 2, 2, 2, 2, 1 },
	{ 4, 1, 2, 1, 1, 1, 1 },
	{ 5, 1, 2, 0, 3, 1, 2 },
	{ 6, 1, 2, 1, 3, 1, 2 },

	/* both ends are same */
	{ 4, 10, 10, 15, 5, 15, 5 },
	{ 4, 10, 10, 10, 10, 10, 10 },

	/* example */
	{ 6, 2110911, 1, 2110911, 1048937, 2110911, 1 },
};

int
main(void)
{
	int i;

	for (i = 0; i < GFARM_ARRAY_LENGTH(range_tests); i++) {
		const struct range_pattern *t = &range_tests[i];
		struct gfpconcat_range r;

		gfpconcat_get_range(t->assigned_offset, t->assigned_size,
		    t->part_offset, t->part_size, &r);
		UT_CHECK(r.pattern == t->expect_pattern,
		    "#%d: pattern %d", i, r.pattern);
		UT_CHECK(r.offset == t->expect_offset &&
		    r.size == t->expect_size, "#%d: offset %lld, size %lld",
		    i, (long long)r.offset, (long long)r.size);
	}
	return (ut_result());
}
