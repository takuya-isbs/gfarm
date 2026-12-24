#define GFARM_USE_STDIO	/* for gfarm_config_read_file() */

#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>

#include <gfarm/gfarm.h>

#include "context.h"
#include "config.h"
#include "metadb_server.h"
#include "quota_info.h"

#include "subr.h"
#include "quota.h"
#include "db_access.h"
#include "db_ops.h"
#include "mdhost.h"
#include "tenant.h"
#include "host.h"
#include "user.h"
#include "group.h"
#include "inode.h"
#include "dir.h"
#include "file_copy.h"
#include "xattr.h"
#include "dirset.h"

#include "gfmd_setup.h"
#include "unit_test.h"

#define ROOT_INUMBER	2	/* see inode.c */

/* the same order with gfmd_modules_init() in gfmd.c */
static void
gfmd_setup_modules(void)
{
	giant_init();
	config_var_init();
	/* this changes gfarm_db_access_type, thus must be called at first */
	gfarm_set_metadb_replication_enabled(0);
	gfarm_backend_db_type = GFARM_BACKEND_DB_TYPE_NONE;
	gfarm_db_access_type = GFARM_DB_ACCESS_TYPE_NONE;
	db_use(&db_none_ops);

	mdhost_init();
	tenant_init();
	host_init();
	user_init();
	group_init();
	quota_init();
	inode_init();
	dir_entry_init();
	file_copy_init();
	symlink_init();
	xattr_init();
	dirset_init();
	quota_dir_init();
}

int
main(void)
{
	struct inode *root;
	gfarm_error_t e;

	e = gfmd_setup_context();
	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s", gfarm_error_string(e));
	if (e != GFARM_ERR_NO_ERROR)
		return (ut_result());
	gfmd_setup_modules();

	giant_lock();
	UT_CHECK(inode_lookup(ROOT_INUMBER) == NULL, "not empty");
	user_initial_entry();
	group_initial_entry();
	inode_initial_entry();
	dir_entry_initial_entry();

	root = inode_lookup(ROOT_INUMBER);
	UT_CHECK(root != NULL, "no root directory");
	if (root != NULL) {
		UT_CHECK(inode_is_dir(root), "root is not a directory");
		UT_CHECK(inode_get_number(root) == ROOT_INUMBER, "%lld",
		    (long long)inode_get_number(root));
	}
	UT_CHECK(user_tenant_lookup(ADMIN_USER_NAME) != NULL,
	    "no administrator");
	UT_CHECK(user_tenant_lookup("nonexistent") == NULL,
	    "unexpected user");
	giant_unlock();
	return (ut_result());
}
