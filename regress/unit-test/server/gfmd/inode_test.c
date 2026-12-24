#include "inode.c"

#include "gfmd_setup.h"
#include "unit_test.h"

static void
root_directory(void)
{
	struct inode *root = inode_lookup(ROOT_INUMBER);

	UT_CHECK(root != NULL, "no root directory");
	if (root == NULL)
		return;
	UT_CHECK(inode_is_dir(root), "root is not a directory");
	UT_CHECK(inode_get_number(root) == ROOT_INUMBER, "%lld",
	    (long long)inode_get_number(root));
	UT_CHECK(inode_get_user(root) == user_tenant_lookup(ADMIN_USER_NAME),
	    "the owner of root is not the administrator");
}

int
main(void)
{
	gfarm_error_t e;

	e = gfmd_setup_modules();
	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s", gfarm_error_string(e));
	if (e != GFARM_ERR_NO_ERROR)
		return (ut_result());
	root_directory();
	UT_CHECK(user_tenant_lookup("nonexistent") == NULL,
	    "unexpected user");
	giant_unlock();
	return (ut_result());
}
