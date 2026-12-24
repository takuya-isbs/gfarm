#include <string.h>

#include "inum_string_list.c"

#include "unit_test.h"

/* the last added one is the first */
static void
check_entry(void *closure, gfarm_ino_t inum, const char *string)
{
	int *n = closure;
	char expected[20];

	--*n;
	snprintf(expected, sizeof(expected), "name%d", *n);
	UT_CHECK(inum == ((gfarm_ino_t)1 << 32) + *n &&
	    strcmp(string, expected) == 0, "#%d: %lld %s", *n,
	    (long long)inum, string);
}

int
main(void)
{
	struct inum_string_list_entry *list = NULL;
	char name[20];
	int i, n = 0;

	inum_string_list_foreach(list, check_entry, &n);
	UT_CHECK(n == 0, "empty");
	for (i = 0; i < 5; i++) {
		snprintf(name, sizeof(name), "name%d", i);
		UT_CHECK(inum_string_list_add(&list,
		    ((gfarm_ino_t)1 << 32) + i, strdup(name)), "add");
	}
	n = 5;
	inum_string_list_foreach(list, check_entry, &n);
	UT_CHECK(n == 0, "%d entries are left", n);
	inum_string_list_free(&list);
	UT_CHECK(list == NULL, "the list isn't cleared");
	return (ut_result());
}
