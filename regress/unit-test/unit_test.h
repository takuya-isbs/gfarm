/*
 * minimal assertion helpers for the unit tests.
 * include this from only one source file of each test program.
 */

#include <stdio.h>

static int ut_checks, ut_failures;

/* a failure is reported, but doesn't stop the test */
#define UT_CHECK(cond, ...) do { \
	ut_checks++; \
	if (!(cond)) { \
		ut_failures++; \
		printf("%s:%d: failed: %s: ", __FILE__, __LINE__, #cond); \
		printf(__VA_ARGS__); \
		printf("\n"); \
	} \
} while (0)

/* the exit status of the test program */
static int
ut_result(void)
{
	printf("%d checks, %d failures\n", ut_checks, ut_failures);
	return (ut_checks == 0 || ut_failures != 0);
}
