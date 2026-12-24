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

/*
 * access control.
 * "file" is owned by "owner" and "group".
 */
static struct inode *file;

/* set the ACL in the same way with xattr_set() */
static void
set_acl(const char *text)
{
	gfarm_acl_t acl;
	void *value;
	size_t size;
	gfarm_mode_t mode;
	int mode_updated;
	gfarm_error_t e;

	(void)inode_xattr_remove(file, 0, GFARM_ACL_EA_ACCESS);
	e = gfs_acl_from_text(text, &acl);
	if (e == GFARM_ERR_NO_ERROR) {
		gfs_acl_sort(acl);
		e = gfs_acl_to_xattr_value(acl, &value, &size);
		gfs_acl_free(acl);
	}
	if (e == GFARM_ERR_NO_ERROR)
		e = acl_convert_for_setxattr(file, tenant_default(),
		    GFARM_ACL_TYPE_ACCESS, &value, &size, &mode,
		    &mode_updated);
	if (e == GFARM_ERR_NO_ERROR) {
		inode_set_mode(file, mode);
		e = inode_xattr_add(file, 0, GFARM_ACL_EA_ACCESS, value, size);
		free(value);
	}
	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s: %s", text,
	    gfarm_error_string(e));
}

static int
permission(const char *username)
{
	return (inode_access_flags(file, tenant_default(),
	    user_tenant_lookup(username)));
}

/* e.g. "rw-" */
static const char *
perm_text(int perm)
{
	static const char *const text[] = {
		"---", "--x", "-w-", "-wx", "r--", "r-x", "rw-", "rwx" };

	return (text[perm & 7]);
}

/* only the class of the user is used, even if the others have permission */
static void
access_by_mode(void)
{
	static const struct {
		const char *user;
		int shift;
	} tests[] = {
		{ "owner", 6 }, { "member", 3 }, { "other", 0 },
	};
	int i, mode, p;

	for (mode = 0; mode <= 0777; mode++) {
		inode_set_mode(file, mode);
		for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
			p = permission(tests[i].user);
			UT_CHECK(p == ((mode >> tests[i].shift) & 7),
			    "mode %03o: %s: %s", mode, tests[i].user,
			    perm_text(p));
		}
		p = permission("root");
		UT_CHECK(p == 7, "mode %03o: root: %s", mode, perm_text(p));
	}

	/* all of the requested permissions are necessary */
	inode_set_mode(file, 0640);
	UT_CHECK(inode_access(file, tenant_default(),
	    user_tenant_lookup("owner"), GFS_R_OK|GFS_W_OK) ==
	    GFARM_ERR_NO_ERROR, "owner");
	UT_CHECK(inode_access(file, tenant_default(),
	    user_tenant_lookup("member"), GFS_R_OK|GFS_W_OK) ==
	    GFARM_ERR_PERMISSION_DENIED, "member");
}

/* the mask is applied to all except the owner and others */
static void
access_by_acl_with_mask(void)
{
	static const struct {
		const char *user, *format;
		int is_masked;
	} tests[] = {
		{ "owner", "u::%s,g::---,o::---,u:other:---,m::%s", 0 },
		{ "member", "u::---,g::%s,o::---,u:other:---,m::%s", 1 },
		{ "other", "u::---,g::---,o::---,u:other:%s,m::%s", 1 },
		{ "member1", "u::---,g::---,o::---,g:group1:%s,m::%s", 1 },
		{ "other", "u::---,g::---,o::%s,g:group1:---,m::%s", 0 },
	};
	char acl[100];
	int i, perm, mask, p;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++)
		for (perm = 0; perm <= 7; perm++)
			for (mask = 0; mask <= 7; mask++) {
				snprintf(acl, sizeof(acl), tests[i].format,
				    perm_text(perm), perm_text(mask));
				set_acl(acl);
				p = permission(tests[i].user);
				UT_CHECK(p == (tests[i].is_masked ?
				    perm & mask : perm), "%s: %s: %s", acl,
				    tests[i].user, perm_text(p));
			}
}

/* the first matched entry is used, even if it denies the access */
static void
access_by_acl_precedence(void)
{
	static const struct {
		const char *user, *acl, *expected;
	} tests[] = {
		{ "owner", "u::---,g::rwx,o::rwx,u:owner:rwx,m::rwx", "---" },
		{ "member", "u::rwx,g::rwx,o::rwx,u:member:---,m::rwx",
		  "---" },
		{ "member", "u::---,g::---,o::---,u:member:rwx,m::rwx",
		  "rwx" },
		{ "member1", "u::rwx,g::rwx,o::rwx,u:member1:r--,"
		  "g:group1:rwx,m::rwx", "r--" },
		{ "member", "u::rwx,g::---,o::rwx,u:other:rwx,m::rwx",
		  "---" },
		{ "member1", "u::rwx,g::rwx,o::rwx,g:group1:---,m::rwx",
		  "---" },
		{ "other", "u::---,g::---,o::r--,u:member:rwx,"
		  "g:group1:rwx,m::rwx", "r--" },
		{ "root", "u::---,g::---,o::---,u:root:---,m::---", "rwx" },
	};
	int i;
	const char *p;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		set_acl(tests[i].acl);
		p = perm_text(permission(tests[i].user));
		UT_CHECK(strcmp(p, tests[i].expected) == 0, "%s: %s: %s",
		    tests[i].acl, tests[i].user, p);
	}
	(void)inode_xattr_remove(file, 0, GFARM_ACL_EA_ACCESS);
}

/* gfarm_root.user and gfarm_root.group */
static void
access_by_root_attribute(void)
{
	static const struct {
		const char *attr, *value;
		const char *user;
		int expected;
	} tests[] = {
		{ GFARM_ROOT_EA_USER, "other", "other", 7 },
		{ GFARM_ROOT_EA_USER, "other", "owner", 0 },
		{ GFARM_ROOT_EA_USER, "nonexistent\nother\n", "other", 7 },
		{ GFARM_ROOT_EA_USER, "owner", "owner", 7 },
		{ GFARM_ROOT_EA_USER, "othe", "other", 0 },
		{ GFARM_ROOT_EA_GROUP, "group1", "member1", 7 },
		{ GFARM_ROOT_EA_GROUP, "group1", "member", 0 },
		{ GFARM_ROOT_EA_GROUP, "nonexistent\ngroup1\n", "member1",
		  7 },
	};
	gfarm_error_t e;
	int i, p;

	inode_set_mode(file, 0);
	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		e = inode_xattr_add(file, 0, tests[i].attr,
		    (char *)tests[i].value, strlen(tests[i].value));
		UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s: %s", tests[i].attr,
		    gfarm_error_string(e));
		p = permission(tests[i].user);
		UT_CHECK(p == tests[i].expected, "%s=%s: %s: %s",
		    tests[i].attr, tests[i].value, tests[i].user,
		    perm_text(p));
		(void)inode_xattr_remove(file, 0, tests[i].attr);
	}
}

static void
access_control(void)
{
	struct user *owner = gfmd_test_enter_user("owner");
	struct group *group;

	(void)gfmd_test_enter_user("member");
	(void)gfmd_test_enter_user("member1");
	(void)gfmd_test_enter_user("other");
	(void)gfmd_test_enter_user("root");
	/* the owner is a member too, but it has to be treated as the owner */
	group = gfmd_test_enter_group("group", "member", "owner");
	(void)gfmd_test_enter_group("group1", "member1", NULL);
	(void)grpassign_add(user_tenant_lookup("root"),
	    group_tenant_lookup(ROOT_GROUP_NAME));

	file = inode_alloc();
	if (file == NULL || inode_init_file(file) != GFARM_ERR_NO_ERROR) {
		UT_CHECK(0, "no memory");
		return;
	}
	file->i_user = owner;
	file->i_group = group;

	access_by_mode();
	access_by_acl_with_mask();
	access_by_acl_precedence();
	access_by_root_attribute();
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
	access_control();
	giant_unlock();
	return (ut_result());
}
