#include "user.c"

#include "gfmd_setup.h"
#include "unit_test.h"

static void
info_verify(void)
{
	static const struct {
		const char *name;
		size_t username, realname, homedir, gsi_dn;
		gfarm_error_t expected;
	} tests[] = {
		{ "normal", 8, 8, 8, 8, GFARM_ERR_NO_ERROR },
		{ "without DN", 8, 8, 8, 0, GFARM_ERR_NO_ERROR },
		{ "longest", GFARM_LOGIN_NAME_MAX, GFARM_USER_REALNAME_MAX,
		  GFARM_PATH_MAX, GFARM_AUTH_USER_ID_MAX,
		  GFARM_ERR_NO_ERROR },
		{ "too long username", GFARM_LOGIN_NAME_MAX + 1, 8, 8, 8,
		  GFARM_ERR_INVALID_ARGUMENT },
		{ "too long realname", 8, GFARM_USER_REALNAME_MAX + 1, 8, 8,
		  GFARM_ERR_INVALID_ARGUMENT },
		{ "too long homedir", 8, 8, GFARM_PATH_MAX + 1, 8,
		  GFARM_ERR_INVALID_ARGUMENT },
		{ "too long DN", 8, 8, 8, GFARM_AUTH_USER_ID_MAX + 1,
		  GFARM_ERR_INVALID_ARGUMENT },
	};
	struct gfarm_user_info ui;
	gfarm_error_t e;
	int i;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		ui.username = gfmd_test_repeat('u', tests[i].username);
		ui.realname = gfmd_test_repeat('r', tests[i].realname);
		ui.homedir = gfmd_test_repeat('h', tests[i].homedir);
		ui.gsi_dn = gfmd_test_repeat('d', tests[i].gsi_dn);
		e = user_info_verify(&ui, tests[i].name);
		UT_CHECK(e == tests[i].expected, "%s: %s", tests[i].name,
		    gfarm_error_string(e));
		gfarm_user_info_free(&ui);
	}
}

static struct user *
enter(const char *username)
{
	struct gfarm_user_info ui;
	struct user *u;
	gfarm_error_t e;

	ui.username = strdup(username);
	ui.realname = strdup("");
	ui.homedir = strdup("/");
	ui.gsi_dn = strdup("");
	e = user_tenant_enter(&ui, &u);
	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s: %s", username,
	    gfarm_error_string(e));
	if (e != GFARM_ERR_NO_ERROR)
		exit(ut_result());
	return (u);
}

/* steps are executed in this order */
static void
auth_id(void)
{
	enum { MODIFY, REMOVE };
	char *longest = gfmd_test_repeat('x', GFARM_AUTH_USER_ID_MAX);
	char *too_long = gfmd_test_repeat('x', GFARM_AUTH_USER_ID_MAX + 1);
	struct user *u1 = enter("user1"), *u2 = enter("user2");
	const struct {
		const char *name;
		int op;
		struct user *user;
		char *type, *id;
		gfarm_error_t expected;
		int update;	/* -1: don't care */
		struct user *owner; /* the owner of the ID after the step */
	} steps[] = {
		{ "add", MODIFY, u1, "SASL", "id1", GFARM_ERR_NO_ERROR,
		  1, u1 },
		{ "same ID", MODIFY, u1, "SASL", "id1", GFARM_ERR_NO_ERROR,
		  0, u1 },
		{ "used by another user", MODIFY, u2, "SASL", "id1",
		  GFARM_ERR_ALREADY_EXISTS, -1, u1 },
		{ "change", MODIFY, u1, "SASL", "id2", GFARM_ERR_NO_ERROR,
		  1, u1 },
		{ "old ID is available", MODIFY, u2, "SASL", "id1",
		  GFARM_ERR_NO_ERROR, 1, u2 },
		{ "longest", MODIFY, u1, "SASL", longest,
		  GFARM_ERR_NO_ERROR, 1, u1 },
		{ "too long", MODIFY, u1, "SASL", too_long,
		  GFARM_ERR_INVALID_ARGUMENT, -1, NULL },
		{ "wrong type", MODIFY, u1, "WrongType", "id3",
		  GFARM_ERR_INVALID_ARGUMENT, -1, NULL },
		{ "type is case sensitive", MODIFY, u1, "sasl", "id3",
		  GFARM_ERR_INVALID_ARGUMENT, -1, NULL },
		{ "X.509 is not supported", MODIFY, u1, "X509", "id3",
		  GFARM_ERR_INVALID_ARGUMENT, -1, NULL },
		{ "remove", REMOVE, u2, "SASL", "id1", GFARM_ERR_NO_ERROR,
		  1, NULL },
		{ "remove again", REMOVE, u2, "SASL", "id1",
		  GFARM_ERR_NO_ERROR, 0, NULL },
		{ "remove wrong type", REMOVE, u2, "WrongType", "id1",
		  GFARM_ERR_INVALID_ARGUMENT, -1, NULL },
	};
	struct user *owner;
	gfarm_error_t e;
	bool update, add;
	int i;

	for (i = 0; i < GFARM_ARRAY_LENGTH(steps); i++) {
		update = add = false;
		if (steps[i].op == MODIFY)
			e = user_auth_id_modify_internal(steps[i].user,
			    steps[i].type, steps[i].id, &update, &add);
		else
			e = user_auth_id_remove_internal(steps[i].user,
			    steps[i].type, &update);
		UT_CHECK(e == steps[i].expected, "%s: %s", steps[i].name,
		    gfarm_error_string(e));
		UT_CHECK(steps[i].update == -1 || steps[i].update == update,
		    "%s: update=%d", steps[i].name, update);
		owner = user_lookup_auth_id(AUTH_USER_ID_TYPE_SASL,
		    steps[i].id);
		UT_CHECK(owner == steps[i].owner, "%s: owner is %s",
		    steps[i].name,
		    owner == NULL ? "none" : user_tenant_name(owner));
	}

	/* the types are independent of each other */
	e = user_auth_id_modify_internal(u2, "Kerberos", longest, &update,
	    &add);
	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s", gfarm_error_string(e));
	UT_CHECK(update && add, "update=%d, add=%d", update, add);
	UT_CHECK(user_lookup_auth_id(AUTH_USER_ID_TYPE_SASL, longest) == u1,
	    "SASL");
	UT_CHECK(user_lookup_auth_id(AUTH_USER_ID_TYPE_KERBEROS, longest)
	    == u2, "Kerberos");

	free(longest);
	free(too_long);
}

int
main(void)
{
	gfarm_error_t e;

	info_verify();

	e = gfmd_setup_modules();
	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s", gfarm_error_string(e));
	if (e != GFARM_ERR_NO_ERROR)
		return (ut_result());
	auth_id();
	giant_unlock();
	return (ut_result());
}
