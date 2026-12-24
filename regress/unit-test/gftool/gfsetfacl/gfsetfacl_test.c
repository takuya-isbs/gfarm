/* the ACL of only one file is held on memory, instead of gfmd */
#define gfs_acl_get_file_cached	test_acl_get_file_cached
#define gfs_acl_set_file	test_acl_set_file
#define gfs_acl_delete_def_file	test_acl_delete_def_file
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

static struct {
	gfarm_acl_t acl[2];	/* NULL, if there isn't any */
	int updates;
} file;

static gfarm_acl_t *
file_acl(gfarm_acl_type_t type)
{
	return (&file.acl[type == GFARM_ACL_TYPE_DEFAULT]);
}

gfarm_error_t
gfs_acl_get_file_cached(const char *path, gfarm_acl_type_t type,
	gfarm_acl_t *aclp)
{
	if (*file_acl(type) == NULL)
		return (GFARM_ERR_NO_SUCH_OBJECT);
	return (gfs_acl_dup(aclp, *file_acl(type)));
}

gfarm_error_t
gfs_acl_set_file(const char *path, gfarm_acl_type_t type, gfarm_acl_t acl)
{
	file.updates++;
	gfs_acl_free(*file_acl(type));
	return (gfs_acl_dup(file_acl(type), acl));
}

gfarm_error_t
gfs_acl_delete_def_file(const char *path)
{
	file.updates++;
	gfs_acl_free(*file_acl(GFARM_ACL_TYPE_DEFAULT));
	*file_acl(GFARM_ACL_TYPE_DEFAULT) = NULL;
	return (GFARM_ERR_NO_ERROR);
}

/*
 * set "acc" and "def" to the file, and execute acl_set().
 * the ACL after that has to be checked by check_file().
 */
static gfarm_error_t
run_acl_set(int is_dir, const char *acc, const char *def,
	const struct gfsetfacl_arg *arg)
{
	struct gfs_stat st;
	struct gfsetfacl_arg a = *arg;
	int i;

	memset(&st, 0, sizeof(st));
	/* the permission is same with BASE */
	st.st_mode = (is_dir ? GFARM_S_IFDIR : GFARM_S_IFREG) | 0750;
	file.acl[0] = acc == NULL ? NULL : acl_from_text(acc);
	file.acl[1] = def == NULL ? NULL : acl_from_text(def);
	for (i = 0; i < 2; i++)	/* same with gfmd */
		gfs_acl_sort(file.acl[i]);
	file.updates = 0;
	return (acl_set("path", &st, &a));
}

/* NULL means that there isn't any ACL */
static void
check_file(const char *name, const char *acc, const char *def)
{
	const char *expected[2] = { acc, def };
	int i;

	for (i = 0; i < 2; i++) {
		UT_CHECK((file.acl[i] == NULL) == (expected[i] == NULL),
		    "%s: %s ACL %s", name, i == 0 ? "access" : "default",
		    file.acl[i] == NULL ? "doesn't exist" : "exists");
		if (file.acl[i] != NULL && expected[i] != NULL)
			check_acl(name, file.acl[i], expected[i]);
		else
			gfs_acl_free(file.acl[i]);
		file.acl[i] = NULL;
	}
}

/* options */
#define OPT_B	0x1
#define OPT_K	0x2
#define OPT_N	0x4
#define OPT_R	0x8	/* -r */
#define OPT_T	0x10
#define OPT_RECURSIVE	0x20

#define DIR	1
#define REG	0

/* "user:u1:r--" and the mask which is calculated from BASE */
#define EXT	BASE ",user:u1:r--,mask::r-x"

static const struct {
	const char *name;
	int is_dir;
	const char *acc, *def;	/* before */
	int options;
	const char *file, *spec; /* -M and -m */
	gfarm_error_t error;
	const char *new_acc, *new_def; /* after */
	int updates;
} option_tests[] = {
	{ "-b", DIR, EXT, EXT, OPT_B, NULL, NULL,
	  GFARM_ERR_NO_ERROR, BASE, NULL, 2 },
	{ "-b without extended ACL", DIR, NULL, NULL, OPT_B, NULL, NULL,
	  GFARM_ERR_NO_ERROR, NULL, NULL, 0 },
	{ "-b -m", DIR, EXT, EXT, OPT_B, NULL, "g:g1:-w-,d:o::r--",
	  GFARM_ERR_NO_ERROR, BASE ",group:g1:-w-,mask::rwx",
	  "user::rwx,group::r-x,other::r--", 2 },
	{ "-k", DIR, EXT, EXT, OPT_K, NULL, NULL,
	  GFARM_ERR_NO_ERROR, EXT, NULL, 1 },

	/* the mask */
	{ "recalculate the mask", REG, BASE ",mask::---", NULL, 0,
	  NULL, "g::rwx", GFARM_ERR_NO_ERROR,
	  "user::rwx,group::rwx,mask::rwx,other::---", NULL, 1 },
	{ "the mask is given", REG, BASE ",mask::rwx", NULL, 0,
	  NULL, "g::rwx,m::---", GFARM_ERR_NO_ERROR,
	  "user::rwx,group::rwx,mask::---,other::---", NULL, 1 },
	{ "add the mask", REG, NULL, NULL, 0,
	  NULL, "u:u1:-w-", GFARM_ERR_NO_ERROR,
	  BASE ",user:u1:-w-,mask::rwx", NULL, 1 },
	{ "the mask isn't added to minimum ACL", REG, NULL, NULL, 0,
	  NULL, "g::rwx", GFARM_ERR_NO_ERROR,
	  "user::rwx,group::rwx,other::---", NULL, 1 },
	{ "-n", REG, BASE ",mask::---", NULL, OPT_N,
	  NULL, "g::rwx", GFARM_ERR_NO_ERROR,
	  "user::rwx,group::rwx,mask::---,other::---", NULL, 1 },
	/* the mask is mandatory, thus the permission of the group is used */
	{ "-n without mask", REG, NULL, NULL, OPT_N,
	  NULL, "u:u1:-w-", GFARM_ERR_NO_ERROR,
	  BASE ",user:u1:-w-,mask::r-x", NULL, 1 },
	{ "-n without mask for default ACL", DIR, NULL, NULL, OPT_N,
	  NULL, "d:u:u1:-w-", GFARM_ERR_NO_ERROR, NULL,
	  BASE ",user:u1:-w-,mask::r-x", 1 },
	{ "-r", REG, BASE ",mask::---", NULL, OPT_R,
	  NULL, "g::rwx,m::---", GFARM_ERR_NO_ERROR,
	  "user::rwx,group::rwx,mask::rwx,other::---", NULL, 1 },
	{ "the mask of default ACL is given", DIR, NULL, EXT, 0,
	  NULL, "d:g::rwx,d:m::--x", GFARM_ERR_NO_ERROR, NULL,
	  "user::rwx,user:u1:r--,group::rwx,mask::--x,other::---", 1 },
	{ "-n for default ACL", DIR, NULL, EXT, OPT_N,
	  NULL, "d:g::rwx", GFARM_ERR_NO_ERROR, NULL,
	  "user::rwx,user:u1:r--,group::rwx,mask::r-x,other::---", 1 },
	{ "-r for default ACL", DIR, NULL, EXT, OPT_R,
	  NULL, "d:g::rwx,d:m::---", GFARM_ERR_NO_ERROR, NULL,
	  "user::rwx,user:u1:r--,group::rwx,mask::rwx,other::---", 1 },

	/* missing entries of default ACL are copied from access ACL */
	{ "fill default ACL", DIR, NULL, NULL, 0, NULL, "d:u:u1:-w-",
	  GFARM_ERR_NO_ERROR, NULL, BASE ",user:u1:-w-,mask::rwx", 1 },
	{ "fill default ACL from new access ACL", DIR, NULL, NULL, 0,
	  NULL, "u::r--,d:o::--x", GFARM_ERR_NO_ERROR,
	  "user::r--,group::r-x,other::---",
	  "user::r--,group::r-x,other::--x", 2 },

	{ "-m overrides -M", REG, NULL, NULL, 0,
	  "user::---\ngroup::---\n", "g::-w-", GFARM_ERR_NO_ERROR,
	  "user::---,group::-w-,other::---", NULL, 1 },
	{ "same ACL isn't updated", DIR, EXT, EXT, 0,
	  NULL, "u:u1:r--,d:u:u1:r--", GFARM_ERR_NO_ERROR, EXT, EXT, 0 },
	{ "-t", DIR, EXT, EXT, OPT_T | OPT_B, NULL, "g::rwx,d:g::rwx",
	  GFARM_ERR_NO_ERROR, EXT, EXT, 0 },

	/* only directory can have default ACL */
	{ "default ACL of a file", REG, NULL, NULL, 0, NULL, "d:g::rwx",
	  GFARM_ERR_INVALID_ARGUMENT, NULL, NULL, 0 },
	{ "-R ignores default ACL of a file", REG, NULL, NULL,
	  OPT_RECURSIVE, NULL, "o::r--,d:g::rwx", GFARM_ERR_NO_ERROR,
	  "user::rwx,group::r-x,other::r--", NULL, 1 },
};

static void
options(void)
{
	struct gfsetfacl_arg arg;
	gfarm_error_t e;
	int i, opt;

	for (i = 0; i < GFARM_ARRAY_LENGTH(option_tests); i++) {
		opt = option_tests[i].options;
		memset(&arg, 0, sizeof(arg));
		arg.remove_acl_acccess = (opt & OPT_B) != 0;
		arg.remove_acl_default = (opt & (OPT_B | OPT_K)) != 0;
		arg.recalc_mask = opt & OPT_N ? -1 : opt & OPT_R ? 1 : 0;
		arg.is_test = (opt & OPT_T) != 0;
		arg.recursive = (opt & OPT_RECURSIVE) != 0;
		arg.acl_file_buf = (char *)option_tests[i].file;
		arg.acl_spec_buf = (char *)option_tests[i].spec;
		e = run_acl_set(option_tests[i].is_dir, option_tests[i].acc,
		    option_tests[i].def, &arg);
		UT_CHECK(e == option_tests[i].error, "%s: %s",
		    option_tests[i].name, gfarm_error_string(e));
		UT_CHECK(file.updates == option_tests[i].updates,
		    "%s: %d updates", option_tests[i].name, file.updates);
		check_file(option_tests[i].name, option_tests[i].new_acc,
		    option_tests[i].new_def);
	}
}

/* the index of entries[] and an array of permissions */
enum { USER_OBJ, USER, GROUP_OBJ, GROUP, MASK, OTHER, NENTRIES };

static const char *const entries[NENTRIES] = {
	"user::", "user:u1:", "group::", "group:g1:", "mask::", "other::",
};

#define NONE	-1	/* no such entry */
#define TEXT_SIZE	200

static char *
perms_to_text(const int *perms, const char *prefix, char *text)
{
	int i, len = 0;

	text[0] = '\0';
	for (i = 0; i < NENTRIES; i++) {
		if (perms[i] == NONE)
			continue;
		len += snprintf(text + len, TEXT_SIZE - len, "%s%s%s%c%c%c",
		    len > 0 ? "," : "", prefix, entries[i],
		    perms[i] & 4 ? 'r' : '-', perms[i] & 2 ? 'w' : '-',
		    perms[i] & 1 ? 'x' : '-');
	}
	return (text);
}

/* change every entry to every permission by -m and -M */
static void
all_permissions(void)
{
	static const int before[][NENTRIES] = {
		{ 7, NONE, 5, NONE, NONE, 0 },	/* minimum ACL */
		{ 6, 4, 1, 2, 7, 3 },
	};
	char before_text[TEXT_SIZE], change_text[TEXT_SIZE];
	char expected_text[TEXT_SIZE], name[TEXT_SIZE * 2 + 10];
	int b, entry, perm, is_default, by_file;
	int change[NENTRIES], expected[NENTRIES];
	struct gfsetfacl_arg arg;
	gfarm_error_t e;

	for (b = 0; b < GFARM_ARRAY_LENGTH(before); b++)
	for (entry = 0; entry < NENTRIES; entry++)
	for (perm = 0; perm <= 7; perm++)
	for (is_default = 0; is_default <= 1; is_default++)
	for (by_file = 0; by_file <= 1; by_file++) {
		memset(change, NONE, sizeof(change));
		change[entry] = perm;
		perms_to_text(change, is_default ? "default:" : "",
		    change_text);
		perms_to_text(before[b], "", before_text);
		snprintf(name, sizeof(name), "%s %s to %s",
		    by_file ? "-M" : "-m", change_text, before_text);

		memcpy(expected, before[b], sizeof(expected));
		expected[entry] = perm;
		/* recalculated, if the mask is not explicitly given */
		if (entry != MASK && (expected[USER] != NONE ||
		    expected[GROUP] != NONE || expected[MASK] != NONE))
			expected[MASK] = expected[GROUP_OBJ] |
			    (expected[USER] == NONE ? 0 : expected[USER]) |
			    (expected[GROUP] == NONE ? 0 : expected[GROUP]);
		perms_to_text(expected, "", expected_text);

		memset(&arg, 0, sizeof(arg));
		if (by_file)
			arg.acl_file_buf = change_text;
		else
			arg.acl_spec_buf = change_text;
		e = run_acl_set(DIR, before_text, before_text, &arg);
		UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s: %s", name,
		    gfarm_error_string(e));
		/* the other ACL isn't changed */
		check_file(name, is_default ? before_text : expected_text,
		    is_default ? expected_text : before_text);
	}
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
	options();
	all_permissions();
	return (ut_result());
}
