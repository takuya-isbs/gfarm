#include <string.h>
#include <sys/types.h>

#include <gfarm/gfarm.h>

#include "id_table.h"

#include "unit_test.h"

#define MAX_LIMIT	300	/* of the IDs in this test */

struct entry {
	gfarm_int32_t id;
	char padding[13];	/* the size isn't a multiple of a pointer */
};

static struct gfarm_id_table_entry_ops entry_ops = { sizeof(struct entry) };

/* entries which have to be in the table */
static struct entry *entries[MAX_LIMIT];

static void
count_entry(void *closure, struct gfarm_id_table *table, gfarm_int32_t id,
	void *data)
{
	int *visited = closure;

	UT_CHECK(id >= 0 && id < MAX_LIMIT && entries[id] == data, "id %d",
	    (int)id);
	if (id >= 0 && id < MAX_LIMIT)
		visited[id]++;
}

static void
count_free(void *closure, gfarm_int32_t id, void *data)
{
	count_entry(closure, NULL, id, data);
}

/* returns 0 if any of the checks fails */
static int
check_all_entries(const char *name, struct gfarm_id_table *table, int step)
{
	int i, failures = ut_failures, visited[MAX_LIMIT] = { 0 };

	gfarm_id_table_foreach(table, visited, count_entry);
	for (i = 0; i < MAX_LIMIT; i++) {
		UT_CHECK(gfarm_id_lookup(table, i) == entries[i],
		    "%s: step %d: lookup %d", name, step, i);
		UT_CHECK(entries[i] == NULL || entries[i]->id == i,
		    "%s: step %d: data of %d is broken", name, step, i);
		UT_CHECK(visited[i] == (entries[i] != NULL),
		    "%s: step %d: foreach visits %d %d times", name, step, i,
		    visited[i]);
	}
	return (ut_failures == failures);
}

/* returns -1, if there is no space */
static int
alloc(const char *name, struct gfarm_id_table *table, int limit)
{
	gfarm_int32_t id = -1;
	struct entry *entry = gfarm_id_alloc(table, &id);

	if (entry == NULL)
		return (-1);
	UT_CHECK(id >= 1 && id < limit, "%s: id %d", name, (int)id);
	if (id < 1 || id >= limit)
		return (-1);
	UT_CHECK(entries[id] == NULL, "%s: id %d is used twice", name,
	    (int)id);
	memset(entry, 0xff, sizeof(*entry));
	entry->id = id;
	entries[id] = entry;
	return (id);
}

static unsigned int
next_random(void)
{
	static unsigned int r = 1;

	r = r * 1103515245 + 12345;
	return (r >> 16);
}

/*
 * repeat allocation and release in a reproducible pseudo random order,
 * and compare the table with entries[].
 * the IDs do not reach the limit here.
 */
static void
random_operations(void)
{
	static const struct {
		const char *name;
		int initial_size, alloc_percentage;
	} tests[] = {
		{ "mostly increase", 3, 70 },
		{ "equal", 10, 50 },
		{ "mostly decrease", 1, 30 },
	};
	struct gfarm_id_table *table;
	int i, step, id, last, r, visited[MAX_LIMIT];

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		memset(entries, 0, sizeof(entries));
		last = 0;
		table = gfarm_id_table_alloc(&entry_ops);
		gfarm_id_table_set_initial_size(table, tests[i].initial_size);
		for (step = 0; step < MAX_LIMIT - 1; step++) {
			if (next_random() % 100 < tests[i].alloc_percentage) {
				id = alloc(tests[i].name, table, MAX_LIMIT);
				UT_CHECK(id == last + 1, "%s: step %d: %d",
				    tests[i].name, step, id);
				last = id;
			} else {
				/* the next used one, or an unused one */
				id = next_random() % (last + 2);
				while (id <= last && entries[id] == NULL)
					id++;
				r = gfarm_id_free(table, id);
				UT_CHECK(r == (entries[id] != NULL),
				    "%s: step %d: free %d: %d",
				    tests[i].name, step, id, r);
				entries[id] = NULL;
				r = gfarm_id_free(table, id);
				UT_CHECK(r == 0, "%s: step %d: free %d again",
				    tests[i].name, step, id);
			}
			if (!check_all_entries(tests[i].name, table, step))
				break;
		}
		memset(visited, 0, sizeof(visited));
		gfarm_id_table_free(table, count_free, visited);
		for (id = 0; id < MAX_LIMIT; id++)
			UT_CHECK(visited[id] == (entries[id] != NULL),
			    "%s: %d is freed %d times", tests[i].name, id,
			    visited[id]);
	}
}

/* the only released ID is reused, after the IDs reach the limit */
static void
full(void)
{
	static const int limit = 6;
	struct gfarm_id_table *table = gfarm_id_table_alloc(&entry_ops);
	int i, id;

	memset(entries, 0, sizeof(entries));
	gfarm_id_table_set_limit(table, limit);
	for (i = 1; i < limit; i++) {
		id = alloc("full", table, limit);
		UT_CHECK(id == i, "full: #%d: %d", i, id);
	}
	for (i = 1; i < limit; i++) {
		id = alloc("full", table, limit);
		UT_CHECK(id == -1, "full: %d is allocated", id);
		(void)gfarm_id_free(table, i);
		entries[i] = NULL;
		id = alloc("full", table, limit);
		UT_CHECK(id == i, "full: %d is allocated instead of %d", id,
		    i);
		if (!check_all_entries("full", table, i))
			break;
	}
	gfarm_id_table_free(table, NULL, NULL);
}

/* the base is used after the IDs reach the limit */
static void
base(void)
{
	static const int expected[] = { 1, 2, 3, 4, 5, 3, 4, 5, 3 };
	struct gfarm_id_table *table = gfarm_id_table_alloc(&entry_ops);
	int i, id;

	memset(entries, 0, sizeof(entries));
	gfarm_id_table_set_base(table, 3);
	gfarm_id_table_set_limit(table, 6);
	for (i = 0; i < GFARM_ARRAY_LENGTH(expected); i++) {
		id = alloc("base", table, 6);
		UT_CHECK(id == expected[i], "base: #%d: %d", i, id);
		if (id == -1)
			break;
		(void)gfarm_id_free(table, id);
		entries[id] = NULL;
	}
	gfarm_id_table_free(table, NULL, NULL);
}

int
main(void)
{
	random_operations();
	full();
	base();
	return (ut_result());
}
