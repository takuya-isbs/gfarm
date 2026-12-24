#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include <gfarm/gfarm.h>

#include "hostspec.h"

#include "unit_test.h"

static struct {
	char *spec, *address;
	int match;
} match_tests[] = {
	{ "*",			"192.0.2.1",	1 },
	{ "192.0.2.1",		"192.0.2.1",	1 },
	{ "192.0.2.1",		"192.0.2.2",	0 },
	{ "192.0.2.0/24",	"192.0.2.255",	1 },
	{ "192.0.2.0/24",	"192.0.3.0",	0 },
	{ "0.0.0.0/0",		"192.0.2.1",	1 },
};

int
main(void)
{
	int i;

	for (i = 0; i < GFARM_ARRAY_LENGTH(match_tests); i++) {
		struct gfarm_hostspec *spec;
		struct sockaddr_in sin;
		gfarm_error_t e;
		int match;

		e = gfarm_hostspec_parse(match_tests[i].spec, &spec);
		UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s: %s",
		    match_tests[i].spec, gfarm_error_string(e));
		if (e != GFARM_ERR_NO_ERROR)
			continue;

		memset(&sin, 0, sizeof(sin));
		sin.sin_family = AF_INET;
		inet_pton(AF_INET, match_tests[i].address, &sin.sin_addr);
		match = gfarm_hostspec_match(spec, NULL,
		    (struct sockaddr *)&sin);
		UT_CHECK(!match == !match_tests[i].match, "%s and %s",
		    match_tests[i].spec, match_tests[i].address);
		gfarm_hostspec_free(spec);
	}
	return (ut_result());
}
