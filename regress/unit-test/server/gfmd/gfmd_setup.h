/*
 * set up gfmd modules on memory, without any configuration file or database
 */

/* only libgfarm and the configuration variables */
gfarm_error_t gfmd_setup_context(void);

/*
 * in addition to that, all modules, the root directory and the administrator.
 * giant_lock() is held after this function.
 */
gfarm_error_t gfmd_setup_modules(void);

/* a string which consists of len characters. the result has to be freed */
char *gfmd_test_repeat(char c, size_t len);

/* these exit in case of an error. a user has to be entered before groups */
struct user;
struct group;
struct user *gfmd_test_enter_user(const char *username);
struct group *gfmd_test_enter_group(const char *groupname,
	const char *member1, const char *member2);	/* or NULL */
