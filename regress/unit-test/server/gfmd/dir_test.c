#include "dir.c"

#include "unit_test.h"

/* sorted by memcmp(3), and the shorter one is the former */
static const struct {
	const char *name;
	int len;
} names[] = {
	{ "\001", 1 }, { " ", 1 }, { "-", 1 }, { ".", 1 }, { "..", 2 },
	{ "...", 3 }, { "..a", 3 }, { ".a", 2 }, { "0", 1 }, { "1", 1 },
	{ "10", 2 }, { "2", 1 }, { "A", 1 }, { "B", 1 }, { "a", 1 },
	{ "a\001", 2 }, { "a b", 3 }, { "a.c", 3 }, { "a.h", 3 },
	{ "aa", 2 }, { "aaa", 3 }, { "ab", 2 }, { "b", 1 }, { "ba", 2 },
	{ "file1", 5 }, { "file10", 6 }, { "file2", 5 }, { "z", 1 },
	{ "\x7f", 1 }, { "\x80", 1 }, { "\xe3\x81\x82", 3 },
	{ "\xff", 1 },
};
#define N	((int)GFARM_ARRAY_LENGTH(names))

static int exists[N];
static char inodes[N];		/* only the addresses are used */
#define INODE(i)	((struct inode *)&inodes[i])

static unsigned int
next_random(void)
{
	static unsigned int r = 1;

	r = r * 1103515245 + 12345;
	return (r >> 16);
}

/* compare all entries with exists[]. returns 0 if any of the checks fails */
static int
check_all_entries(Dir dir, int step)
{
	DirCursor cursor, c;
	DirEntry entry;
	gfarm_off_t pos;
	char *name;
	int i, len, count = 0, ok = 0, failures = ut_failures;

	if (dir_cursor_set_pos(dir, 0, &cursor))
		ok = 1;
	for (i = 0; i < N; i++) {
		entry = dir_lookup(dir, names[i].name, names[i].len);
		UT_CHECK((entry != NULL) == exists[i], "step %d: lookup %s",
		    step, names[i].name);
		c = NULL;
		UT_CHECK(dir_cursor_lookup(dir, names[i].name, names[i].len,
		    &c) == exists[i] && c == entry,
		    "step %d: cursor of %s", step, names[i].name);
		if (!exists[i] || entry == NULL)
			continue;

		/* the order of the entries */
		UT_CHECK(ok && dir_cursor_get_entry(dir, &cursor) == entry,
		    "step %d: %s isn't the next", step, names[i].name);
		name = dir_entry_get_name(entry, &len);
		UT_CHECK(len == names[i].len &&
		    memcmp(name, names[i].name, len) == 0,
		    "step %d: %s: name %.*s", step, names[i].name, len, name);
		UT_CHECK(dir_entry_get_inode(entry) == INODE(i),
		    "step %d: inode of %s", step, names[i].name);

		/* the position is the sequence number */
		pos = dir_cursor_get_pos(dir, &cursor);
		UT_CHECK(pos == count, "step %d: position of %s: %d, not %d",
		    step, names[i].name, (int)pos, count);
		UT_CHECK(dir_cursor_set_pos(dir, count, &c) && c == entry,
		    "step %d: position %d isn't %s", step, count,
		    names[i].name);
		count++;
		ok = dir_cursor_next(dir, &cursor);
	}
	UT_CHECK(!ok, "step %d: extra entries", step);
	UT_CHECK(dir_get_entry_count(dir) == count,
	    "step %d: %d entries, not %d", step,
	    (int)dir_get_entry_count(dir), count);
	UT_CHECK(!dir_cursor_set_pos(dir, count, &c), "step %d: position %d",
	    step, count);
	c = NULL;	/* the end of the directory */
	UT_CHECK(dir_cursor_get_pos(dir, &c) == count, "step %d: end", step);
	UT_CHECK(!dir_cursor_next(dir, &c), "step %d: end", step);
	return (ut_failures == failures);
}

static void
enter(Dir dir, int i, int step)
{
	int created = -1;
	DirEntry entry, old = dir_lookup(dir, names[i].name, names[i].len);

	entry = dir_enter(dir, names[i].name, names[i].len, &created);
	UT_CHECK(entry != NULL && created == !exists[i],
	    "step %d: enter %s: %d", step, names[i].name, created);
	UT_CHECK(!exists[i] || entry == old, "step %d: %s is replaced", step,
	    names[i].name);
	if (created)
		dir_entry_set_inode(entry, INODE(i));
	exists[i] = 1;
}

/* in a reproducible pseudo random order */
static void
random_operations(void)
{
	Dir dir = dir_alloc();
	int i, r, step;

	memset(exists, 0, sizeof(exists));
	check_all_entries(dir, -1);
	for (step = 0; step < 3000; step++) {
		i = next_random() % N;
		/* increase and decrease entries by turns */
		if (next_random() % 100 < (step / 200 % 2 ? 25 : 75)) {
			enter(dir, i, step);
		} else {
			r = dir_remove_entry(dir, names[i].name,
			    names[i].len);
			UT_CHECK(r == exists[i], "step %d: remove %s: %d",
			    step, names[i].name, r);
			exists[i] = 0;
		}
		if (!check_all_entries(dir, step))
			break;
	}
	dir_free(dir);
}

/* remove entries at the cursor, during the traverse of the directory */
static void
remove_at_cursor(void)
{
	Dir dir = dir_alloc();
	DirCursor cursor;
	int i, r;

	memset(exists, 0, sizeof(exists));
	for (i = N - 1; i >= 0; i--)
		enter(dir, i, i);
	dir_cursor_set_pos(dir, 0, &cursor);
	for (i = 0; i < N; i++) {
		if (i % 3 == 0) {
			r = dir_cursor_next(dir, &cursor);
		} else {
			r = dir_cursor_remove_entry(dir, &cursor);
			exists[i] = 0;
		}
		UT_CHECK(r == (i < N - 1), "remove #%d: %d", i, r);
	}
	UT_CHECK(!dir_cursor_remove_entry(dir, &cursor), "end");
	check_all_entries(dir, N);
	dir_free(dir);
}

static void
name_and_inode(void)
{
	Dir dir = dir_alloc();
	DirCursor cursor;
	struct inode *inode = NULL;
	char *name = NULL;
	gfarm_error_t e;

	memset(exists, 0, sizeof(exists));
	enter(dir, 5, 0);
	dir_cursor_set_pos(dir, 0, &cursor);
	e = dir_cursor_get_name_and_inode(dir, &cursor, &name, &inode);
	UT_CHECK(e == GFARM_ERR_NO_ERROR && name != NULL &&
	    strcmp(name, names[5].name) == 0 && inode == INODE(5), "%s",
	    gfarm_error_string(e));
	free(name);
	dir_cursor_next(dir, &cursor);
	e = dir_cursor_get_name_and_inode(dir, &cursor, &name, &inode);
	UT_CHECK(e == GFARM_ERR_NO_ERROR && name == NULL && inode == NULL,
	    "end: %s", gfarm_error_string(e));
	dir_free(dir);
}

static void
dot(void)
{
	static const struct {
		const char *name;
		int expected;
	} tests[] = {
		{ ".", 1 }, { "..", 1 }, { "...", 0 }, { ".a", 0 },
		{ "a", 0 }, { "a.", 0 }, { "", 0 },
	};
	int i, r;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		r = name_is_dot_or_dotdot(tests[i].name,
		    strlen(tests[i].name));
		UT_CHECK(r == tests[i].expected, "<%s>: %d", tests[i].name,
		    r);
		r = string_is_dot_or_dotdot(tests[i].name);
		UT_CHECK(r == tests[i].expected, "<%s>: %d", tests[i].name,
		    r);
	}
	/* not terminated */
	UT_CHECK(name_is_dot_or_dotdot(".a", 1), ".");
	UT_CHECK(name_is_dot_or_dotdot("..a", 2), "..");
}

int
main(void)
{
	random_operations();
	remove_at_cursor();
	name_and_inode();
	dot();
	return (ut_result());
}
