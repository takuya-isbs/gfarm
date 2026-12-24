#include "config.c"

#include "unit_test.h"

/* words of a line */

static void
words(void)
{
	static const struct {
		const char *line;
		const char *words[4];
		gfarm_error_t error;	/* after the words */
	} tests[] = {
		{ "", { NULL }, GFARM_ERR_NO_ERROR },
		{ " \t\n", { NULL }, GFARM_ERR_NO_ERROR },
		{ "# comment\n", { NULL }, GFARM_ERR_NO_ERROR },
		{ "a b\n", { "a", "b" }, GFARM_ERR_NO_ERROR },
		{ " \ta \t b \n", { "a", "b" }, GFARM_ERR_NO_ERROR },
		{ "no newline", { "no", "newline" }, GFARM_ERR_NO_ERROR },
		{ "a # b\n", { "a" }, GFARM_ERR_NO_ERROR },

		/* quotations */
		{ "'a b' c\n", { "a b", "c" }, GFARM_ERR_NO_ERROR },
		{ "\"a b\" c\n", { "a b", "c" }, GFARM_ERR_NO_ERROR },
		{ "a'b c'd\"e f\"g\n", { "ab cde fg" }, GFARM_ERR_NO_ERROR },
		{ "'' \"\" a\n", { "", "", "a" }, GFARM_ERR_NO_ERROR },
		{ "'#' \"#\" \\#\n", { "#", "#", "#" }, GFARM_ERR_NO_ERROR },
		{ "'\"' \"'\"\n", { "\"", "'" }, GFARM_ERR_NO_ERROR },

		/* only \" and \\ are special in "..." */
		{ "a\\ b \\' \\\\\n", { "a b", "'", "\\" },
		  GFARM_ERR_NO_ERROR },
		{ "\"a\\\"b\" \"a\\\\b\" \"a\\b\"\n",
		  { "a\"b", "a\\b", "a\\b" }, GFARM_ERR_NO_ERROR },
		{ "'a\\' b\n", { "a\\", "b" }, GFARM_ERR_NO_ERROR },

		{ "a 'b\n", { "a" }, GFARM_ERRMSG_UNTERMINATED_SINGLE_QUOTE },
		{ "a \"b\n", { "a" }, GFARM_ERRMSG_UNTERMINATED_DOUBLE_QUOTE },
		{ "a \"b\\\n", { "a" },
		  GFARM_ERRMSG_UNTERMINATED_DOUBLE_QUOTE },
		{ "a 'b", { "a" }, GFARM_ERRMSG_UNTERMINATED_SINGLE_QUOTE },
		{ "a b\\", { "a" }, GFARM_ERRMSG_INCOMPLETE_ESCAPE },
	};
	char buf[100], *p, *word;
	gfarm_error_t e;
	int i, j;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		snprintf(buf, sizeof(buf), "%s", tests[i].line);
		p = buf;
		for (j = 0; tests[i].words[j] != NULL; j++) {
			e = gfarm_strtoken(&p, &word);
			UT_CHECK(e == GFARM_ERR_NO_ERROR && word != NULL &&
			    strcmp(word, tests[i].words[j]) == 0,
			    "<%s>: #%d: %s <%s>", tests[i].line, j,
			    gfarm_error_string(e),
			    word == NULL ? "(null)" : word);
		}
		word = NULL;
		e = gfarm_strtoken(&p, &word);
		UT_CHECK(e == tests[i].error && word == NULL,
		    "<%s>: end: %s <%s>", tests[i].line,
		    gfarm_error_string(e), word == NULL ? "(null)" : word);
	}
}

/* directives */

static gfarm_error_t
read_config(const char *text, int *linenop)
{
	FILE *fp = fmemopen((char *)text, strlen(text), "r");

	*linenop = 0;	/* not set unless an error occurs */
	if (fp == NULL)
		return (GFARM_ERR_NO_MEMORY);
	/* this closes fp */
	return (gfarm_config_read_file(fp, linenop, "config_text"));
}

/* the variables which are used in the following tests */
static void
reset_variables(void)
{
	gfarm_write_verify =
	gfarm_write_verify_interval =
	gfarm_replica_check_remove_grace_used_space_ratio =
	gfarm_spool_server_back_channel_rcvbuf_limit =
	gfarm_xattr_size_limit =
	gfarm_max_directory_depth =
	gfarm_ctxp->metadb_server_port =
	gfarm_ctxp->log_level =
	gfarm_ctxp->include_nesting_limit = GFARM_CONFIG_MISC_DEFAULT;
	gfarm_ctxp->schedule_busy_load = GFARM_CONFIG_MISC_DEFAULT;
	gfarm_spool_base_load = GFARM_CONFIG_MISC_DEFAULT;
	free(gfarm_ctxp->metadb_server_name);
	gfarm_ctxp->metadb_server_name = NULL;
	free(gfarm_digest);
	gfarm_digest = NULL;
	gfarm_atime_type = GFARM_ATIME_DEFAULT;
	staticp->minimum_free_disk_space = GFARM_CONFIG_MISC_DEFAULT;
}

static void
integer_values(void)
{
	const struct {
		const char *text;
		int *var, expected;
	} tests[] = {
		{ "write_verify_interval 10\n",
		  &gfarm_write_verify_interval, 10 },
		{ "write_verify_interval 0\n",
		  &gfarm_write_verify_interval, 0 },
		{ "write_verify_interval 2147483647\n",
		  &gfarm_write_verify_interval, INT_MAX },
		{ "write_verify_interval -2147483648\n",
		  &gfarm_write_verify_interval, INT_MIN },
		{ "  write_verify_interval   \"10\"   # comment\n",
		  &gfarm_write_verify_interval, 10 },
		/* the first line has precedence */
		{ "write_verify_interval 1\nwrite_verify_interval 2\n",
		  &gfarm_write_verify_interval, 1 },

		{ "write_verify enable\n", &gfarm_write_verify, 1 },
		{ "write_verify disable\n", &gfarm_write_verify, 0 },
		{ "write_verify disable\nwrite_verify enable\n",
		  &gfarm_write_verify, 0 },

		{ "replica_check_remove_grace_used_space_ratio 0\n",
		  &gfarm_replica_check_remove_grace_used_space_ratio, 0 },
		{ "replica_check_remove_grace_used_space_ratio 100\n",
		  &gfarm_replica_check_remove_grace_used_space_ratio, 100 },

		{ "spool_server_back_channel_rcvbuf_limit 4096\n",
		  &gfarm_spool_server_back_channel_rcvbuf_limit, 4096 },
		{ "spool_server_back_channel_rcvbuf_limit disable\n",
		  &gfarm_spool_server_back_channel_rcvbuf_limit,
		  GFARM_BACK_CHANNEL_SOCKBUF_LIMIT_UNLIMITED },

		{ "max_directory_depth 16\n", &gfarm_max_directory_depth,
		  16 },
		{ "max_directory_depth 65536\n", &gfarm_max_directory_depth,
		  65536 },

		{ "metadb_server_port 1\n",
		  &gfarm_ctxp->metadb_server_port, 1 },
		{ "metadb_server_port 65535\n",
		  &gfarm_ctxp->metadb_server_port, 65535 },

		{ "log_level warning\n", &gfarm_ctxp->log_level,
		  LOG_WARNING },
	};
	gfarm_error_t e;
	int i, lineno;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		reset_variables();
		e = read_config(tests[i].text, &lineno);
		UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s: %s", tests[i].text,
		    gfarm_error_string(e));
		UT_CHECK(*tests[i].var == tests[i].expected, "%s: %d",
		    tests[i].text, *tests[i].var);
	}
}

static void
other_values(void)
{
	static const char text[] =
	    "\n"
	    "# comment\n"
	    "metadb_server_host 'host 1'\n"
	    "metadb_server_host host2\n"
	    "spool_base_load 0.5\n"
	    "minimum_free_disk_space 3G\n"
	    "minimum_free_disk_space 4G\n"
	    "atime disable\n"
	    "atime strict\n"
	    "digest md5\n";
	static const struct {
		const char *text;
		long long expected;	/* 1000 times of the value */
	} loads[] = {
		{ "schedule_busy_load_thresh 0\n", 0 },
		{ "schedule_busy_load_thresh 2\n", 2000 },
		{ "schedule_busy_load_thresh 0.5\n", 500 },
		{ "schedule_busy_load_thresh 12.345\n", 12345 },
		{ "schedule_busy_load_thresh 0.001\n", 1 },
		{ "schedule_busy_load_thresh 0.0019\n", 1 }, /* truncated */
	};
	gfarm_error_t e;
	int i, lineno;

	reset_variables();
	e = read_config(text, &lineno);
	UT_CHECK(e == GFARM_ERR_NO_ERROR, "line %d: %s", lineno,
	    gfarm_error_string(e));
	UT_CHECK(gfarm_ctxp->metadb_server_name != NULL &&
	    strcmp(gfarm_ctxp->metadb_server_name, "host 1") == 0, "%s",
	    gfarm_ctxp->metadb_server_name);
	UT_CHECK(gfarm_spool_base_load == 0.5, "%f", gfarm_spool_base_load);
	UT_CHECK(gfarm_get_minimum_free_disk_space() ==
	    (gfarm_off_t)3 * 1024 * 1024 * 1024, "%lld",
	    (long long)gfarm_get_minimum_free_disk_space());
	UT_CHECK(gfarm_atime_type_get() == GFARM_ATIME_DISABLE, "%d",
	    (int)gfarm_atime_type_get());
	UT_CHECK(gfarm_digest != NULL && strcmp(gfarm_digest, "md5") == 0,
	    "%s", gfarm_digest == NULL ? "(null)" : gfarm_digest);

	for (i = 0; i < GFARM_ARRAY_LENGTH(loads); i++) {
		reset_variables();
		e = read_config(loads[i].text, &lineno);
		UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s: %s", loads[i].text,
		    gfarm_error_string(e));
		UT_CHECK(gfarm_ctxp->schedule_busy_load == loads[i].expected,
		    "%s: %lld", loads[i].text,
		    (long long)gfarm_ctxp->schedule_busy_load);
	}
}

static void
metadb_servers(void)
{
	static const struct {
		const char *host;
		int port;
	} servers[] = {
		{ "server1", 601 }, { "server2", 1 }, { "server3", 65535 },
	};
	struct gfarm_filesystem *fs[3];
	gfarm_error_t e;
	int i, lineno;

	/* 601 is the default port */
	e = read_config("metadb_server_list server1 server2:1\n"
	    "metadb_server_list server3:65535\n", &lineno);
	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s", gfarm_error_string(e));
	for (i = 0; i < 3; i++) {
		fs[i] = gfarm_filesystem_get(servers[i].host, servers[i].port);
		UT_CHECK(fs[i] != NULL, "%s:%d", servers[i].host,
		    servers[i].port);
	}
	UT_CHECK(fs[0] == fs[1], "servers in a line are not grouped");
	UT_CHECK(fs[0] != fs[2], "different file systems are not separated");
	UT_CHECK(gfarm_filesystem_get("server2", 601) == NULL, "server2:601");
}

static void
errors(void)
{
	static const struct {
		const char *text;
		gfarm_error_t error;
		int lineno;
	} tests[] = {
		{ "nonexistent_directive\n", GFARM_ERRMSG_UNKNOWN_KEYWORD,
		  1 },
		{ "Write_Verify enable\n", GFARM_ERRMSG_UNKNOWN_KEYWORD, 1 },
		{ "\n# comment\nwrite_verify enable\n'a\nunknown\n",
		  GFARM_ERRMSG_UNTERMINATED_SINGLE_QUOTE, 4 },

		{ "write_verify_interval\n", GFARM_ERRMSG_MISSING_ARGUMENT,
		  1 },
		{ "write_verify_interval # 10\n",
		  GFARM_ERRMSG_MISSING_ARGUMENT, 1 },
		{ "write_verify_interval 1 2\n",
		  GFARM_ERRMSG_TOO_MANY_ARGUMENTS, 1 },
		{ "write_verify_interval \"1\n",
		  GFARM_ERRMSG_UNTERMINATED_DOUBLE_QUOTE, 1 },
		{ "write_verify_interval a\n", GFARM_ERRMSG_INTEGER_EXPECTED,
		  1 },
		{ "write_verify_interval ''\n",
		  GFARM_ERRMSG_INTEGER_EXPECTED, 1 },
		{ "write_verify_interval 10s\n",
		  GFARM_ERRMSG_INVALID_CHARACTER, 1 },
		{ "write_verify_interval 2147483648\n",
		  GFARM_ERR_RESULT_OUT_OF_RANGE, 1 },
		{ "write_verify_interval -2147483649\n",
		  GFARM_ERR_RESULT_OUT_OF_RANGE, 1 },
		{ "write_verify_interval 99999999999999999999\n",
		  GFARM_ERR_RESULT_OUT_OF_RANGE, 1 },

		{ "write_verify\n", GFARM_ERRMSG_MISSING_ARGUMENT, 1 },
		{ "write_verify yes\n",
		  GFARM_ERRMSG_ENABLED_OR_DISABLED_EXPECTED, 1 },
		{ "write_verify enabled\n",
		  GFARM_ERRMSG_ENABLED_OR_DISABLED_EXPECTED, 1 },

		{ "replica_check_remove_grace_used_space_ratio 101\n",
		  GFARM_ERR_INVALID_ARGUMENT, 1 },
		{ "replica_check_remove_grace_used_space_ratio -1\n",
		  GFARM_ERR_INVALID_ARGUMENT, 1 },

		{ "spool_base_load a\n",
		  GFARM_ERRMSG_FLOATING_POINT_NUMBER_EXPECTED, 1 },
		{ "spool_base_load 0.5a\n", GFARM_ERRMSG_INVALID_CHARACTER,
		  1 },

		{ "schedule_busy_load_thresh 1.\n",
		  GFARM_ERRMSG_FLOATING_POINT_NUMBER_EXPECTED, 1 },
		{ "schedule_busy_load_thresh 1.2.3\n",
		  GFARM_ERRMSG_FLOATING_POINT_NUMBER_EXPECTED, 1 },
		{ "schedule_busy_load_thresh -1\n",
		  GFARM_ERRMSG_INVALID_CHARACTER, 1 },
		{ "schedule_busy_load_thresh 99999999999999999999\n",
		  GFARM_ERR_RESULT_OUT_OF_RANGE, 1 },

		{ "xattr_size_limit 2147483647\n",
		  GFARM_ERR_VALUE_TOO_LARGE_TO_BE_STORED_IN_DATA_TYPE, 1 },
		{ "max_directory_depth 15\n",
		  GFARM_ERR_NUMERICAL_ARGUMENT_OUT_OF_DOMAIN, 1 },
		{ "max_directory_depth 65537\n",
		  GFARM_ERR_NUMERICAL_ARGUMENT_OUT_OF_DOMAIN, 1 },

		{ "metadb_server_host\n", GFARM_ERRMSG_MISSING_ARGUMENT, 1 },
		{ "metadb_server_port 0\n", GFARM_ERR_INVALID_ARGUMENT, 1 },
		{ "metadb_server_port -1\n", GFARM_ERR_INVALID_ARGUMENT, 1 },
		{ "metadb_server_port 65536\n", GFARM_ERR_INVALID_ARGUMENT,
		  1 },
		{ "metadb_server_list :601\n", GFARM_ERR_INVALID_ARGUMENT,
		  1 },
		{ "metadb_server_list host:\n", GFARM_ERR_INVALID_ARGUMENT,
		  1 },
		{ "metadb_server_list host:0\n", GFARM_ERR_INVALID_ARGUMENT,
		  1 },
		{ "metadb_server_list host:65536\n",
		  GFARM_ERR_INVALID_ARGUMENT, 1 },

		{ "log_level nonexistent\n",
		  GFARM_ERRMSG_INVALID_SYSLOG_PRIORITY_LEVEL, 1 },
		{ "atime nonexistent\n", GFARM_ERR_INVALID_ARGUMENT, 1 },
		{ "digest nonexistent\n", GFARM_ERRMSG_INVALID_DIGEST_TYPE,
		  1 },
		{ "metadb_server_long_term_lock_type nonexistent\n",
		  GFARM_ERR_INVALID_ARGUMENT, 1 },

		{ "auth\n", GFARM_ERRMSG_MISSING_1ST_AUTH_COMMAND_ARGUMENT,
		  1 },
		{ "auth enable\n",
		  GFARM_ERRMSG_MISSING_2ND_AUTH_METHOD_ARGUMENT, 1 },
		{ "auth enable sharedsecret\n",
		  GFARM_ERRMSG_MISSING_3RD_HOST_SPEC_ARGUMENT, 1 },
		{ "auth enable sharedsecret * *\n",
		  GFARM_ERRMSG_TOO_MANY_ARGUMENTS, 1 },
		{ "auth nonexistent sharedsecret *\n",
		  GFARM_ERRMSG_UNKNOWN_AUTH_SUBCOMMAND, 1 },
		{ "auth enable nonexistent *\n",
		  GFARM_ERRMSG_UNKNOWN_AUTH_METHOD, 1 },
		{ "auth enable sharedsecret *\n"
		  "auth disable ALL 192.168.0.0/16\n"
		  "auth enable sharedsecret 192.168.0.0/33\n",
		  GFARM_ERRMSG_TOO_BIG_NETMASK, 3 },
		{ "auth_trial_order\n", GFARM_ERRMSG_MISSING_ARGUMENT, 1 },
		{ "auth_trial_order sharedsecret nonexistent\n",
		  GFARM_ERRMSG_UNKNOWN_AUTH_METHOD, 1 },
		{ "known_network\n", GFARM_ERRMSG_MISSING_ADDRESS_ARGUMENT,
		  1 },
		{ "sockopt\n", GFARM_ERRMSG_MISSING_SOCKOPT_OPTION_ARGUMENT,
		  1 },
		{ "local_user_map\n",
		  GFARM_ERRMSG_MISSING_USER_MAP_FILE_ARGUMENT, 1 },
		{ "local_user_map /nonexistent host:0\n",
		  GFARM_ERR_INVALID_ARGUMENT, 1 },

		{ "\ninclude /nonexistent/config\n",
		  GFARM_ERR_NO_SUCH_FILE_OR_DIRECTORY, 2 },
		{ "include_nesting_limit 0\ninclude /nonexistent/config\n",
		  GFARM_ERR_TOO_MANY_OPEN_FILES, 2 },
	};
	gfarm_error_t e;
	int i, lineno;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		reset_variables();
		e = read_config(tests[i].text, &lineno);
		UT_CHECK(e == tests[i].error, "%s: %s", tests[i].text,
		    gfarm_error_string(e));
		UT_CHECK(lineno == tests[i].lineno, "%s: line %d",
		    tests[i].text, lineno);
	}
}

int
main(void)
{
	gfarm_error_t e = gfarm_context_init();

	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s", gfarm_error_string(e));
	if (e != GFARM_ERR_NO_ERROR)
		return (ut_result());
	gflog_initialize();
	words();
	integer_values();
	other_values();
	metadb_servers();
	errors();
	return (ut_result());
}
