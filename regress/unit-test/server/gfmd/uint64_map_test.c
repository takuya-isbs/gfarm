#include "uint64_map.c"

#include "unit_test.h"

#define BIG	((gfarm_uint64_t)1 << 32)

/* a key is entered "count" times, and visited in ascending order */
static const struct {
	gfarm_uint64_t key;
	int count;
} entries[] = {
	{ 0, 1 }, { 1, 3 }, { 2, 2 }, { BIG, 1 }, { BIG + 1, 2 },
	{ BIG * 2 + 1, 1 }, { ~(gfarm_uint64_t)0, 3 },
};
#define N	((int)GFARM_ARRAY_LENGTH(entries))

struct closure {
	int visited, stop;
};

static int
check_entry(void *closure, struct uint64_to_uint64_map_entry *entry)
{
	struct closure *c = closure;
	int i = c->visited++;

	UT_CHECK(i < N && uint64_to_uint64_map_entry_key(entry) ==
	    entries[i].key && uint64_to_uint64_map_entry_value(entry) ==
	    entries[i].count, "#%d: key %llu, value %llu", i,
	    (unsigned long long)uint64_to_uint64_map_entry_key(entry),
	    (unsigned long long)uint64_to_uint64_map_entry_value(entry));
	return (c->visited == c->stop);
}

int
main(void)
{
	struct uint64_to_uint64_map *map = uint64_to_uint64_map_new();
	struct closure c = { 0, 0 };
	gfarm_uint64_t value;
	int i, n, r, size = 0;

	r = uint64_to_uint64_map_foreach(map, &c, check_entry);
	UT_CHECK(r == 0 && c.visited == 0, "empty: %d", c.visited);

	for (n = 1; n <= 3; n++)
		for (i = N - 1; i >= 0; i--) {
			if (entries[i].count < n)
				continue;
			value = 0;
			r = uint64_to_uint64_map_inc_value(map,
			    entries[i].key, &value);
			UT_CHECK(r == 1 && value == n, "#%d: value %llu", i,
			    (unsigned long long)value);
			if (n == 1)
				size++;
			UT_CHECK(uint64_to_uint64_map_size(map) == size,
			    "#%d: size %d", i,
			    (int)uint64_to_uint64_map_size(map));
		}

	r = uint64_to_uint64_map_foreach(map, &c, check_entry);
	UT_CHECK(r == 0 && c.visited == N, "%d, visited %d", r, c.visited);
	c.visited = 0;
	c.stop = 3;
	r = uint64_to_uint64_map_foreach(map, &c, check_entry);
	UT_CHECK(r == 1 && c.visited == 3, "interrupt: %d, visited %d", r,
	    c.visited);
	uint64_to_uint64_map_free(map);
	return (ut_result());
}
