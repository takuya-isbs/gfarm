#include "host.c"

#include "gfmd_setup.h"
#include "unit_test.h"

int
main(void)
{
	static const struct {
		const char *name;
		size_t hostname_len, arch_len;
		int ncpu, port;
		gfarm_error_t expected;
	} tests[] = {
		{ "normal", 10, 10, 2, 600, GFARM_ERR_NO_ERROR },
		{ "longest hostname", GFARM_HOST_NAME_MAX, 10, 2, 600,
		  GFARM_ERR_NO_ERROR },
		{ "too long hostname", GFARM_HOST_NAME_MAX + 1, 10, 2, 600,
		  GFARM_ERR_INVALID_ARGUMENT },
		{ "longest architecture", 10,
		  GFARM_HOST_ARCHITECTURE_NAME_MAX, 2, 600,
		  GFARM_ERR_NO_ERROR },
		{ "too long architecture", 10,
		  GFARM_HOST_ARCHITECTURE_NAME_MAX + 1, 2, 600,
		  GFARM_ERR_INVALID_ARGUMENT },
		{ "no cpu", 10, 10, 0, 600, GFARM_ERR_NO_ERROR },
		{ "negative ncpu", 10, 10, -1, 600,
		  GFARM_ERR_INVALID_ARGUMENT },
		{ "smallest port", 10, 10, 2, 1, GFARM_ERR_NO_ERROR },
		{ "port 0", 10, 10, 2, 0, GFARM_ERR_INVALID_ARGUMENT },
		{ "negative port", 10, 10, 2, -1,
		  GFARM_ERR_INVALID_ARGUMENT },
		{ "largest port", 10, 10, 2, 65535, GFARM_ERR_NO_ERROR },
		{ "too big port", 10, 10, 2, 65536,
		  GFARM_ERR_INVALID_ARGUMENT },
	};
	struct gfarm_host_info hi;
	gfarm_error_t e;
	int i;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		memset(&hi, 0, sizeof(hi));
		hi.hostname = gfmd_test_repeat('h', tests[i].hostname_len);
		hi.architecture = gfmd_test_repeat('a', tests[i].arch_len);
		hi.ncpu = tests[i].ncpu;
		hi.port = tests[i].port;
		e = host_info_verify(&hi, tests[i].name);
		UT_CHECK(e == tests[i].expected, "%s: %s", tests[i].name,
		    gfarm_error_string(e));
		free(hi.hostname);
		free(hi.architecture);
	}
	return (ut_result());
}
