#include "quota_dir.c"

#include "unit_test.h"
#include "gfmd_setup.h"

#define N	5	/* inode numbers are from 1 to N */

struct closure {
	int visited[N + 1];
	gfarm_ino_t remove_at, remove, stop;
	struct quota_dir *list;
};

/* another traverse, while the removed one is still referred by visit() */
static int
visit_another(void *closure, struct quota_dir *qd)
{
	struct closure *c = closure;

	UT_CHECK(quota_dir_get_inum(qd) != c->remove, "%d is visited",
	    (int)c->remove);
	return (0);
}

static void
visit_another_all(void *closure, struct quota_dir *qd)
{
	(void)visit_another(closure, qd);
}

static int
visit(void *closure, struct quota_dir *qd)
{
	struct closure *c = closure;
	gfarm_ino_t inum = quota_dir_get_inum(qd);

	UT_CHECK(inum >= 1 && inum <= N, "%d", (int)inum);
	if (inum < 1 || inum > N)
		return (1);
	c->visited[inum]++;
	if (inum == c->remove_at) {
		quota_dir_remove_in_cache(c->remove);
		quota_dir_foreach_in_dirset(c->list, c, visit_another_all);
		(void)quota_dir_foreach_in_dirset_interruptible(c->list, c,
		    visit_another);
	}
	return (inum == c->stop);
}

static void
visit_all(void *closure, struct quota_dir *qd)
{
	(void)visit(closure, qd);
}

/* expected: '1' if the inode is visited */
static void
check_visited(const char *name, struct closure *c, const char *expected)
{
	int i;

	for (i = 1; i <= N; i++)
		UT_CHECK(c->visited[i] == expected[i - 1] - '0',
		    "%s: %d is visited %d times", name, i, c->visited[i]);
}

static void
enter(struct dirset *ds)
{
	int i;
	gfarm_error_t e;

	for (i = 1; i <= N; i++) {
		if (quota_dir_get_dirset_by_inum(i) != NULL)
			continue;
		e = quota_dir_enter(i, ds, NULL);
		UT_CHECK(e == GFARM_ERR_NO_ERROR, "%d: %s", i,
		    gfarm_error_string(e));
	}
}

/* directories may be removed, while giant_lock is released */
static void
remove_during_foreach(struct user *u)
{
	static const struct {
		const char *name;
		gfarm_ino_t at, remove, stop;
		const char *expected;
		int interrupted;
	} tests[] = {
		{ "nothing", 0, 0, 0, "11111", 0 },
		{ "current one", 2, 2, 0, "11111", 0 },
		{ "next one", 2, 3, 0, "11011", 0 },
		{ "previous one", 2, 1, 0, "11111", 0 },
		{ "last one is the current one", 5, 5, 0, "11111", 0 },
		{ "last one is the next one", 4, 5, 0, "11110", 0 },
		{ "interrupted", 0, 0, 3, "11100", 1 },
		{ "interrupted at the removed one", 3, 3, 3, "11100", 1 },
	};
	struct dirset *ds;
	struct quota_dir *list;
	struct closure c;
	gfarm_error_t e;
	int i, n, r;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		e = user_enter_dirset(u, "foreach", 0, &ds);
		UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s",
		    gfarm_error_string(e));
		if (e != GFARM_ERR_NO_ERROR)
			return;
		dirset_add_dir(ds, &list);	/* to get the list */
		dirset_remove_dir(ds);
		enter(ds);

		memset(&c, 0, sizeof(c));
		c.remove_at = tests[i].at;
		c.remove = tests[i].remove;
		c.stop = tests[i].stop;
		c.list = list;
		r = quota_dir_foreach_in_dirset_interruptible(list, &c,
		    visit);
		UT_CHECK(r == tests[i].interrupted, "%s: %d", tests[i].name,
		    r);
		check_visited(tests[i].name, &c, tests[i].expected);

		/* the removed one is not visited any more */
		memset(&c, 0, sizeof(c));
		quota_dir_foreach_in_dirset(list, &c, visit_all);
		for (n = 1; n <= N; n++)
			UT_CHECK(c.visited[n] == (n != tests[i].remove),
			    "%s: %d is visited %d times after that",
			    tests[i].name, n, c.visited[n]);

		for (n = 1; n <= N; n++)
			(void)quota_dir_remove_in_cache(n);
		e = user_remove_dirset(u, "foreach");
		UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s: %s", tests[i].name,
		    gfarm_error_string(e));
	}
}

int
main(void)
{
	struct user *u;
	struct dirset *ds1, *ds2;
	gfarm_error_t e = gfmd_setup_modules();

	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s", gfarm_error_string(e));
	if (e != GFARM_ERR_NO_ERROR)
		return (ut_result());
	u = gfmd_test_enter_user("user1");
	if (user_enter_dirset(u, "set1", 0, &ds1) != GFARM_ERR_NO_ERROR ||
	    user_enter_dirset(u, "set2", 0, &ds2) != GFARM_ERR_NO_ERROR) {
		UT_CHECK(0, "user_enter_dirset()");
		return (ut_result());
	}

	UT_CHECK(quota_dir_get_dirset_by_inum(1) == NULL, "not entered yet");
	UT_CHECK(quota_dir_enter(1, ds1, NULL) == GFARM_ERR_NO_ERROR, "1");
	UT_CHECK(quota_dir_enter(2, ds2, NULL) == GFARM_ERR_NO_ERROR, "2");
	UT_CHECK(quota_dir_get_dirset_by_inum(1) == ds1, "1");
	UT_CHECK(quota_dir_get_dirset_by_inum(2) == ds2, "2");

	/* a directory belongs to only one directory set */
	e = quota_dir_enter(1, ds2, NULL);
	UT_CHECK(e == GFARM_ERR_ALREADY_EXISTS, "%s", gfarm_error_string(e));
	UT_CHECK(quota_dir_get_dirset_by_inum(1) == ds1, "moved");

	/* a directory set in use cannot be removed */
	e = user_remove_dirset(u, "set1");
	UT_CHECK(e == GFARM_ERR_DIRECTORY_QUOTA_EXISTS, "%s",
	    gfarm_error_string(e));
	e = quota_dir_remove_in_cache(1);
	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s", gfarm_error_string(e));
	UT_CHECK(quota_dir_get_dirset_by_inum(1) == NULL, "removed");
	e = quota_dir_remove_in_cache(1);
	UT_CHECK(e == GFARM_ERR_NO_SUCH_OBJECT, "%s", gfarm_error_string(e));
	e = user_remove_dirset(u, "set1");
	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s", gfarm_error_string(e));

	e = quota_dir_enter(1, ds2, NULL);
	UT_CHECK(e == GFARM_ERR_NO_ERROR &&
	    quota_dir_get_dirset_by_inum(1) == ds2, "%s",
	    gfarm_error_string(e));
	(void)quota_dir_remove_in_cache(1);
	(void)quota_dir_remove_in_cache(2);

	remove_during_foreach(u);
	return (ut_result());
}
