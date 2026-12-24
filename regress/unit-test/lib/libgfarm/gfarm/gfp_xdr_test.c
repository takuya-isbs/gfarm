#include <stdarg.h>	/* gfp_xdr.h needs this */
#include <stdlib.h>
#include <string.h>

#include <gfarm/gfarm.h>

#include "iobuffer.h"
#include "gfp_xdr.h"

#include "unit_test.h"

#define FORMAT		"ils"
#define INT32_VALUE	7
#define INT64_VALUE	((gfarm_int64_t)1 << 40)
#define STRING_VALUE	"abc"
/* a string is sent as its length and its contents */
#define MESSAGE_SIZE	(4 + 8 + 4 + 3)

/* a connection on memory */
struct memory {
	char buffer[1024];
	int written, consumed;
};

static gfarm_error_t
memory_nop(void *cookie, int fd)
{
	return (GFARM_ERR_NO_ERROR);
}

static int
memory_recv_is_ready(void *cookie)
{
	struct memory *m = cookie;

	return (m->consumed < m->written);
}

static int
memory_read(struct gfarm_iobuffer *b, void *cookie, int fd,
	void *data, int length)
{
	struct memory *m = cookie;

	if (length > m->written - m->consumed)
		length = m->written - m->consumed;
	memcpy(data, m->buffer + m->consumed, length);
	m->consumed += length;
	return (length);
}

static int
memory_write(struct gfarm_iobuffer *b, void *cookie, int fd,
	void *data, int length)
{
	struct memory *m = cookie;

	if (length > sizeof(m->buffer) - m->written)
		length = sizeof(m->buffer) - m->written;
	memcpy(m->buffer + m->written, data, length);
	m->written += length;
	return (length);
}

static struct gfp_iobuffer_ops memory_ops = {
	memory_nop, memory_nop, memory_recv_is_ready,
	memory_read, memory_read, memory_write, memory_write,
};

/* send a message, and receive only the first "size" bytes of it */
static void
test_recv(int size)
{
	struct memory m = { "", 0, 0 };
	struct gfp_xdr *conn;
	gfarm_error_t e;
	gfarm_int32_t i32 = 0;
	gfarm_int64_t i64 = 0;
	char *s = NULL;
	int eof = 0;

	e = gfp_xdr_new(&memory_ops, &m, -1,
	    GFP_XDR_NEW_RECV|GFP_XDR_NEW_SEND, &conn);
	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s", gfarm_error_string(e));
	if (e != GFARM_ERR_NO_ERROR)
		return;

	e = gfp_xdr_send(conn, FORMAT, INT32_VALUE, INT64_VALUE, STRING_VALUE);
	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s", gfarm_error_string(e));
	e = gfp_xdr_flush(conn);
	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s", gfarm_error_string(e));
	UT_CHECK(m.written == MESSAGE_SIZE, "%d", m.written);

	m.written = size;
	e = gfp_xdr_recv(conn, 1, &eof, FORMAT, &i32, &i64, &s);
	if (size == MESSAGE_SIZE) {
		UT_CHECK(e == GFARM_ERR_NO_ERROR && !eof,
		    "%s, eof:%d", gfarm_error_string(e), eof);
		UT_CHECK(i32 == INT32_VALUE, "%d", (int)i32);
		UT_CHECK(i64 == INT64_VALUE, "%lld", (long long)i64);
		UT_CHECK(s != NULL && strcmp(s, STRING_VALUE) == 0,
		    "%s", s == NULL ? "(null)" : s);
		free(s);
	} else {
		UT_CHECK(e != GFARM_ERR_NO_ERROR || eof,
		    "cut at %d is not detected", size);
	}
	gfp_xdr_free(conn);
}

int
main(void)
{
	int size;

	for (size = 0; size <= MESSAGE_SIZE; size++)
		test_recv(size);
	return (ut_result());
}
