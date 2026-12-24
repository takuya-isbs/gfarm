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
