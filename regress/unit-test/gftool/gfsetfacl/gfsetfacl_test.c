#define main gfsetfacl_main
#include "gfsetfacl.c"
#undef main

#include "unit_test.h"

#define BASE	"user::rwx,group::r-x,other::---"

static const struct {
	const char *name, *acl, *change, *expected;
} merge_tests[] = {
	{ "add a user", BASE, "user:u1:r--",
	  BASE ",user:u1:r--" },
	{ "add a group", BASE, "group:g1:rw-",
	  BASE ",group:g1:rw-" },
	{ "replace the owner", BASE, "user::r--",
	  "user::r--,group::r-x,other::---" },
	{ "replace a user", BASE ",user:u1:r--", "user:u1:rwx",
	  BASE ",user:u1:rwx" },
	{ "a user and a group of the same name", BASE ",user:x:r--",
	  "group:x:rwx", BASE ",user:x:r--,group:x:rwx" },
};

static const struct {
	const char *name, *acl, *expected;
} remove_tests[] = {
	{ "minimum ACL", BASE, BASE },
	{ "extended ACL", BASE ",user:u1:rwx,group:g1:rwx,mask::rwx", BASE },
	{ "the mask is applied to the group",
	  BASE ",user:u1:rwx,mask::r--",
	  "user::rwx,group::r--,other::---" },
};

static gfarm_acl_t
acl_from_text(const char *text)
{
	gfarm_acl_t acl = NULL;
	gfarm_error_t e = gfs_acl_from_text(text, &acl);

	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s: %s", text,
	    gfarm_error_string(e));
	return (acl);
}

/* the order of the entries is ignored. this frees "acl" */
static void
check_acl(const char *name, gfarm_acl_t acl, const char *expected_text)
{
	gfarm_acl_t expected = acl_from_text(expected_text);
	char *text = NULL;

	gfs_acl_sort(acl);
	gfs_acl_sort(expected);
	gfs_acl_to_text(acl, &text, NULL);
	UT_CHECK(gfs_acl_cmp(acl, expected) == 0, "%s:\n%s", name,
	    text == NULL ? "(null)" : text);
	free(text);
	gfs_acl_free(acl);
	gfs_acl_free(expected);
}

int
main(void)
{
	gfarm_acl_t acl, change;
	gfarm_error_t e;
	int i;

	for (i = 0; i < GFARM_ARRAY_LENGTH(merge_tests); i++) {
		acl = acl_from_text(merge_tests[i].acl);
		change = acl_from_text(merge_tests[i].change);
		e = merge_acl(&acl, change);
		UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s: %s",
		    merge_tests[i].name, gfarm_error_string(e));
		gfs_acl_free(change);
		check_acl(merge_tests[i].name, acl, merge_tests[i].expected);
	}
	for (i = 0; i < GFARM_ARRAY_LENGTH(remove_tests); i++) {
		acl = acl_from_text(remove_tests[i].acl);
		e = remove_extended_acl(acl);
		UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s: %s",
		    remove_tests[i].name, gfarm_error_string(e));
		check_acl(remove_tests[i].name, acl, remove_tests[i].expected);
	}
	return (ut_result());
}
