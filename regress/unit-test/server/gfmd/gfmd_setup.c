#define GFARM_USE_STDIO	/* for gfarm_config_read_file() */

#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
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

/* metadb_server_host is mandatory, but it's never connected */
static char config_text[] = "metadb_server_host localhost\n";

gfarm_error_t
gfmd_setup_context(void)
{
	gfarm_error_t e;
	FILE *config;
	int lineno;

	if ((e = gfarm_context_init()) != GFARM_ERR_NO_ERROR)
		return (e);
	gflog_initialize();
	config = fmemopen(config_text, sizeof(config_text) - 1, "r");
	if (config == NULL)
		return (GFARM_ERR_NO_MEMORY);
	/* this closes config */
	e = gfarm_config_read_file(config, &lineno, "config_text");
	if (e != GFARM_ERR_NO_ERROR)
		return (e);
	gfarm_config_set_default_ports();
	gfarm_config_set_default_misc();
	return (GFARM_ERR_NO_ERROR);
}

/* the same order with gfmd_modules_init() in gfmd.c */
gfarm_error_t
gfmd_setup_modules(void)
{
	gfarm_error_t e;

	if ((e = gfmd_setup_context()) != GFARM_ERR_NO_ERROR)
		return (e);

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

	giant_lock();
	user_initial_entry();
	group_initial_entry();
	inode_initial_entry();
	dir_entry_initial_entry();
	return (GFARM_ERR_NO_ERROR);
}

char *
gfmd_test_repeat(char c, size_t len)
{
	char *s = malloc(len + 1);

	if (s == NULL)
		abort();
	memset(s, c, len);
	s[len] = '\0';
	return (s);
}

static char *
strdup_or_abort(const char *s)
{
	char *r = strdup(s);

	if (r == NULL)
		abort();
	return (r);
}

struct user *
gfmd_test_enter_user(const char *username)
{
	struct gfarm_user_info ui;
	struct user *u;
	gfarm_error_t e;

	ui.username = strdup_or_abort(username);
	ui.realname = strdup_or_abort("");
	ui.homedir = strdup_or_abort("/");
	ui.gsi_dn = strdup_or_abort("");
	e = user_tenant_enter(&ui, &u);
	if (e != GFARM_ERR_NO_ERROR) {
		printf("user %s: %s\n", username, gfarm_error_string(e));
		exit(EXIT_FAILURE);
	}
	return (u);
}

struct group *
gfmd_test_enter_group(const char *groupname, const char *member1,
	const char *member2)
{
	struct gfarm_group_info gi;
	gfarm_error_t e;

	gi.groupname = strdup_or_abort(groupname);
	gi.usernames = calloc(2, sizeof(gi.usernames[0]));
	if (gi.usernames == NULL)
		abort();
	gi.nusers = 0;
	if (member1 != NULL)
		gi.usernames[gi.nusers++] = strdup_or_abort(member1);
	if (member2 != NULL)
		gi.usernames[gi.nusers++] = strdup_or_abort(member2);
	e = group_info_add(&gi);
	if (e != GFARM_ERR_NO_ERROR) {
		printf("group %s: %s\n", groupname, gfarm_error_string(e));
		exit(EXIT_FAILURE);
	}
	return (group_tenant_lookup(groupname));
}
