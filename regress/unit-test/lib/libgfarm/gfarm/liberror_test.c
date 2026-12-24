#include "liberror.c"

#include "unit_test.h"

#define PRIVATE_MIN	(GFARM_ERR_PRIVATE_BEGIN + 0)
#define PRIVATE_MAX	(GFARM_ERR_PRIVATE_BEGIN + 2)

static const char *private_messages[] = { "first", "second", "third" };

static const char *
private_error_string(void *cookie, int e)
{
	const char **messages = cookie;

	if (e < PRIVATE_MIN || e > PRIVATE_MAX)
		return ("out of range");
	return (messages[e - PRIVATE_MIN]);
}

static void
check_string(gfarm_error_t e, const char *expected)
{
	const char *s = gfarm_error_string(e);

	UT_CHECK(s != NULL && strcmp(s, expected) == 0,
	    "error %d: \"%s\" is expected, but \"%s\"", e, expected,
	    s == NULL ? "(null)" : s);
}

static void
error_range(void)
{
	static const struct {
		int min, max;
	} invalid[] = {
		/* less than the range for private errors */
		{ GFARM_ERR_PRIVATE_BEGIN - 1, GFARM_ERR_PRIVATE_BEGIN + 9 },
		{ 1, 2 },
		{ PRIVATE_MAX + 2, PRIVATE_MAX + 1 },
		/* overlapping with the existing range */
		{ PRIVATE_MIN, PRIVATE_MAX },
		{ PRIVATE_MIN, PRIVATE_MIN },
		{ PRIVATE_MIN + 1, PRIVATE_MAX + 5 },
	};
	struct gfarm_error_domain *domain;
	gfarm_error_t e;
	int i;

	check_string(PRIVATE_MIN, "unknown error"); /* not registered yet */

	e = gfarm_error_range_alloc(PRIVATE_MIN, PRIVATE_MAX,
	    private_error_string, private_messages, &domain);
	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%d", e);

	check_string(PRIVATE_MIN - 1, "unknown error");
	check_string(PRIVATE_MIN, "first");
	check_string(PRIVATE_MIN + 1, "second");
	check_string(PRIVATE_MAX, "third");
	check_string(PRIVATE_MAX + 1, "unknown error");

	for (i = 0; i < GFARM_ARRAY_LENGTH(invalid); i++) {
		e = gfarm_error_range_alloc(invalid[i].min, invalid[i].max,
		    private_error_string, private_messages, &domain);
		UT_CHECK(e == GFARM_ERR_NUMERICAL_ARGUMENT_OUT_OF_DOMAIN,
		    "invalid[%d]: %d", i, e);
	}

	/* the next to the existing range */
	e = gfarm_error_range_alloc(PRIVATE_MAX + 1, PRIVATE_MAX + 1,
	    private_error_string, private_messages, &domain);
	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%d", e);
	check_string(PRIVATE_MAX, "third");
	check_string(PRIVATE_MAX + 1, "out of range");
}

static void
all_messages(void)
{
	gfarm_error_t e;
	const char *s;

	/* the tables have to be extended, when an error is added */
	UT_CHECK(GFARM_ARRAY_LENGTH(errcode_string) == GFARM_ERR_NUMBER,
	    "%d", (int)GFARM_ARRAY_LENGTH(errcode_string));
	UT_CHECK(GFARM_ARRAY_LENGTH(errmsg_string) ==
	    GFARM_ERRMSG_END - GFARM_ERRMSG_BEGIN,
	    "%d", (int)GFARM_ARRAY_LENGTH(errmsg_string));

	for (e = 0; e < GFARM_ERR_NUMBER; e++) {
		s = gfarm_error_string(e);
		UT_CHECK(s != NULL && *s != '\0', "error %d", e);
	}
	for (e = GFARM_ERRMSG_BEGIN; e < GFARM_ERRMSG_END; e++) {
		s = gfarm_error_string(e);
		UT_CHECK(s != NULL && *s != '\0', "error %d", e);
	}
	check_string(GFARM_ERR_NO_ERROR, "success");
	check_string(-1, "unknown error");
	check_string(GFARM_ERR_NUMBER, "unknown error");
	check_string(GFARM_ERRMSG_BEGIN - 1, "unknown error");
	check_string(GFARM_ERRMSG_END, "unknown error");
}

static void
error_to_errno(void)
{
	static const struct {
		gfarm_error_t e;
		int eno;
	} tests[] = {
		{ GFARM_ERR_NO_ERROR, 0 },
		{ GFARM_ERR_OPERATION_NOT_PERMITTED, EPERM },
		{ GFARM_ERR_NO_SUCH_FILE_OR_DIRECTORY, ENOENT },
		{ GFARM_ERR_PERMISSION_DENIED, EACCES },
		{ GFARM_ERR_ALREADY_EXISTS, EEXIST },
		{ GFARM_ERR_NO_SPACE, ENOSPC },
		{ GFARM_ERR_DISK_QUOTA_EXCEEDED, EDQUOT },
		/* errors which don't have the corresponding errno */
		{ GFARM_ERR_CHECKSUM_MISMATCH, EIO },
		{ GFARM_ERR_FILE_BUSY, EBUSY },
		{ GFARM_ERR_DIRECTORY_QUOTA_EXISTS, ENOTEMPTY },
		{ GFARM_ERR_UNKNOWN, EINVAL },
		/* out of range */
		{ -1, EINVAL },
		{ GFARM_ERR_NUMBER, EINVAL },
		{ GFARM_ERR_NUMBER + 1, EINVAL },
		{ GFARM_ERRMSG_BEGIN, EINVAL },
	};
	gfarm_error_t e;
	int i, eno;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		eno = gfarm_error_to_errno(tests[i].e);
		UT_CHECK(eno == tests[i].eno, "error %d: %d", tests[i].e,
		    eno);
	}
	/* an error must not be treated as a success */
	for (e = 1; e < GFARM_ERR_NUMBER; e++)
		UT_CHECK(gfarm_error_to_errno(e) != 0, "error %d", e);
	for (e = GFARM_ERRMSG_BEGIN; e <= GFARM_ERRMSG_END; e++)
		UT_CHECK(gfarm_error_to_errno(e) != 0, "error %d", e);
}

/* errno defined by POSIX.1, except ones for obsolete STREAMS */
static const int posix_errno[] = {
	E2BIG, EACCES, EADDRINUSE, EADDRNOTAVAIL, EAFNOSUPPORT, EAGAIN,
	EALREADY, EBADF, EBUSY, ECHILD, ECONNABORTED, ECONNREFUSED,
	ECONNRESET, EDEADLK, EDESTADDRREQ, EDOM, EDQUOT, EEXIST, EFAULT,
	EFBIG, EHOSTUNREACH, EIDRM, EILSEQ, EINPROGRESS, EINTR, EINVAL,
	EIO, EISCONN, EISDIR, ELOOP, EMFILE, EMLINK, EMSGSIZE,
	ENAMETOOLONG, ENETDOWN, ENETUNREACH, ENFILE, ENOBUFS, ENODEV,
	ENOENT, ENOEXEC, ENOLCK, ENOMEM, ENOMSG, ENOPROTOOPT, ENOSPC,
	ENOSYS, ENOTCONN, ENOTDIR, ENOTEMPTY, ENOTSOCK, ENOTTY, ENXIO,
	EOPNOTSUPP, EOVERFLOW, EPERM, EPIPE, EPROTO, EPROTONOSUPPORT,
	EPROTOTYPE, ERANGE, EROFS, ESPIPE, ESRCH, ESTALE, ETIMEDOUT,
	ETXTBSY, EXDEV,
};

static void
errno_to_error(void)
{
	int i, j, eno;
	gfarm_error_t e;
	const char *s;

	/* errno has to be restored after being sent via network */
	for (i = 0; i < GFARM_ARRAY_LENGTH(posix_errno); i++) {
		eno = posix_errno[i];
		e = gfarm_errno_to_error(eno);
		UT_CHECK(e > 0 && e < GFARM_ERR_NUMBER, "errno %d: %d",
		    eno, e);
		UT_CHECK(gfarm_error_to_errno(e) == eno, "errno %d: %d",
		    eno, gfarm_error_to_errno(e));
	}
	UT_CHECK(gfarm_errno_to_error(0) == GFARM_ERR_NO_ERROR, "%d",
	    gfarm_errno_to_error(0));

	/* see the comment of gfarm_errno_error_map_table[] */
	for (i = 0; i < GFARM_ARRAY_LENGTH(gfarm_errno_error_map_table);
	    i++) {
		for (j = 0; j < i; j++)
			UT_CHECK(gfarm_errno_error_map_table[i].gfarm_error !=
			    gfarm_errno_error_map_table[j].gfarm_error,
			    "[%d] and [%d]", i, j);
	}

	/* the first entry has priority, if errno has two or more entries */
	UT_CHECK(gfarm_errno_to_error(EPERM) ==
	    GFARM_ERR_OPERATION_NOT_PERMITTED, "%d",
	    gfarm_errno_to_error(EPERM));
	UT_CHECK(gfarm_errno_to_error(EBUSY) == GFARM_ERR_DEVICE_BUSY, "%d",
	    gfarm_errno_to_error(EBUSY));

	/* the message is available even if there is no corresponding error */
	e = gfarm_errno_to_error(ENOTUNIQ);
	s = gfarm_error_string(e);
	UT_CHECK(e >= GFARM_ERR_FOREIGN_BEGIN, "%d", e);
	UT_CHECK(strcmp(s, strerror(ENOTUNIQ)) == 0, "%s", s);
	UT_CHECK(gfarm_errno_to_error(-1) == GFARM_ERR_UNKNOWN, "%d",
	    gfarm_errno_to_error(-1));
}

int
main(void)
{
	error_range();
	all_messages();
	error_to_errno();
	errno_to_error();
	return (ut_result());
}
