#include <stdarg.h>	/* gfp_xdr.h needs this */
#include <stdlib.h>
#include <string.h>

#include <gfarm/gfarm.h>

#include "liberror.h"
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

static struct gfp_xdr *
new_connection(struct memory *m)
{
	struct gfp_xdr *conn;
	gfarm_error_t e = gfp_xdr_new(&memory_ops, m, -1,
	    GFP_XDR_NEW_RECV|GFP_XDR_NEW_SEND, &conn);

	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s", gfarm_error_string(e));
	if (e != GFARM_ERR_NO_ERROR)
		exit(ut_result());
	return (conn);
}

/* send a message, and receive only the first "size" bytes of it */
static void
test_recv(int size)
{
	struct memory m = { "", 0, 0 };
	struct gfp_xdr *conn = new_connection(&m);
	gfarm_error_t e;
	gfarm_int32_t i32 = 0;
	gfarm_int64_t i64 = 0;
	char *s = NULL;
	int eof = 0;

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

/* the representation in the network and in the journal */
static void
test_encoding(void)
{
	static const char message[] =
	    "\xfe"				/* c */
	    "\x12\x34"				/* h */
	    "\xff\xff\xff\xfe"			/* i */
	    "\x01\x23\x45\x67\x89\xab\xcd\xef"	/* l */
	    "\x00\x00\x00\x02" "ab"		/* s */
	    "\x00\x00\x00\x03" "cde"		/* S */
	    "\x00\x00\x00\x04" "f\0gh"		/* b */
	    "ij";				/* r */
	static const int size = sizeof(message) - 1;
	struct memory m = { "", 0, 0 };
	struct gfp_xdr *conn = new_connection(&m);
	gfarm_error_t e;
	size_t s = 100;

	e = gfp_xdr_send(conn, "chilsSbr", 0xfe, 0x1234, (gfarm_int32_t)-2,
	    (gfarm_int64_t)0x0123456789abcdefLL, "ab", "cdeX", (size_t)3,
	    (size_t)4, "f\0gh", (size_t)2, "ijX");
	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s", gfarm_error_string(e));
	e = gfp_xdr_flush(conn);
	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s", gfarm_error_string(e));
	UT_CHECK(m.written == size && memcmp(m.buffer, message, size) == 0,
	    "%d bytes", m.written);

	e = gfp_xdr_send_size_add(&s, "chilsSbr", 0xfe, 0x1234,
	    (gfarm_int32_t)-2, (gfarm_int64_t)0x0123456789abcdefLL, "ab",
	    "cdeX", (size_t)3, (size_t)4, "f\0gh", (size_t)2, "ijX");
	UT_CHECK(e == GFARM_ERR_NO_ERROR && s == 100 + size, "%s, %d",
	    gfarm_error_string(e), (int)s);
	gfp_xdr_free(conn);
}

static void
test_all_formats(void)
{
	struct memory m = { "", 0, 0 };
	struct gfp_xdr *conn = new_connection(&m);
	gfarm_error_t e;
	gfarm_int8_t c = 0;	/* may be unsigned, if char is so */
	gfarm_int16_t h = 0;
	gfarm_int32_t i = 0;
	gfarm_int64_t l = 0;
	double f = 0;
	char *s = NULL, *b2 = NULL, b1[4];
	size_t len1 = 0, len2 = 0, rest = 1000;
	int eof = 1;

	e = gfp_xdr_send(conn, "chilfsbbi", -3, -300, (gfarm_int32_t)-70000,
	    -INT64_VALUE, -1.5, "", (size_t)2, "\0z", (size_t)3, "x\0y", 9);
	UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s", gfarm_error_string(e));
	(void)gfp_xdr_flush(conn);
	memset(b1, '!', sizeof(b1));
	e = gfp_xdr_recv_sized(conn, 1, 1, &rest, &eof, "chilfsbB", &c, &h,
	    &i, &l, &f, &s, sizeof(b1), &len1, b1, &len2, &b2);
	UT_CHECK(e == GFARM_ERR_NO_ERROR && !eof, "%s, eof:%d",
	    gfarm_error_string(e), eof);
	UT_CHECK((gfarm_uint8_t)c == 0xfd && h == -300 && i == -70000 &&
	    l == -INT64_VALUE && f == -1.5, "%d %d %d %lld %f", c, h, (int)i, (long long)l, f);
	UT_CHECK(s != NULL && s[0] == '\0', "empty string");
	UT_CHECK(len1 == 2 && memcmp(b1, "\0z!!", 4) == 0, "%d", (int)len1);
	UT_CHECK(len2 == 3 && b2 != NULL && memcmp(b2, "x\0y", 3) == 0, "%d",
	    (int)len2);
	/* the last "i" is left */
	UT_CHECK(rest == 1000 - (m.written - 4) &&
	    m.consumed == m.written - 4, "%d, %d", (int)rest, m.consumed);
	free(s);
	free(b2);
	gfp_xdr_free(conn);
}

/* data which exceed the buffer of the receiver are abandoned */
static void
test_small_buffer(void)
{
	struct memory m = { "", 0, 0 };
	struct gfp_xdr *conn = new_connection(&m);
	gfarm_error_t e;
	gfarm_int32_t i = 0;
	char b[4];
	size_t len = 0;
	int eof = 1;

	(void)gfp_xdr_send(conn, "bi", (size_t)5, "abcde", INT32_VALUE);
	(void)gfp_xdr_flush(conn);
	memset(b, '!', sizeof(b));
	e = gfp_xdr_recv(conn, 1, &eof, "bi", (size_t)3, &len, b, &i);
	UT_CHECK(e == GFARM_ERR_NO_ERROR && !eof, "%s, eof:%d",
	    gfarm_error_string(e), eof);
	UT_CHECK(len == 5 && memcmp(b, "abc!", 4) == 0, "%d <%.4s>",
	    (int)len, b);
	UT_CHECK(i == INT32_VALUE, "%d", (int)i);
	gfp_xdr_free(conn);
}

/* a message must not exceed the size which is specified by the header */
static void
test_sized(void)
{
	size_t size, rest;
	gfarm_error_t e, expected;
	int eof;

	for (size = 0; size <= MESSAGE_SIZE + 1; size++) {
		struct memory m = { "", 0, 0 };
		struct gfp_xdr *conn = new_connection(&m);
		gfarm_int32_t i32;
		gfarm_int64_t i64;
		char *s = NULL;

		(void)gfp_xdr_send(conn, FORMAT "i", INT32_VALUE, INT64_VALUE,
		    STRING_VALUE, 0);
		(void)gfp_xdr_flush(conn);
		rest = size;
		e = gfp_xdr_recv_sized(conn, 1, 1, &rest, &eof, FORMAT, &i32,
		    &i64, &s);
		expected = size < MESSAGE_SIZE ?
		    GFARM_ERR_PROTOCOL : GFARM_ERR_NO_ERROR;
		UT_CHECK(e == expected && !eof, "%d: %s, eof:%d", (int)size,
		    gfarm_error_string(e), eof);
		UT_CHECK(m.consumed + rest == size, "%d: %d consumed, %d left",
		    (int)size, m.consumed, (int)rest);
		if (e != GFARM_ERR_NO_ERROR)
			UT_CHECK(s == NULL, "%d: not cleared", (int)size);
		else
			free(s);
		gfp_xdr_free(conn);
	}
}

static void
test_invalid_format(void)
{
	struct memory m = { "", 0, 0 };
	struct gfp_xdr *conn = new_connection(&m);
	gfarm_error_t e;
	gfarm_int32_t i;
	size_t size = 0;
	int eof;

	e = gfp_xdr_send(conn, "i?", INT32_VALUE);
	UT_CHECK(e == GFARM_ERRMSG_GFP_XDR_SEND_INVALID_FORMAT_CHARACTER,
	    "%s", gfarm_error_string(e));
	e = gfp_xdr_send_size_add(&size, "i?", INT32_VALUE);
	UT_CHECK(e == GFARM_ERRMSG_GFP_XDR_SEND_INVALID_FORMAT_CHARACTER,
	    "%s", gfarm_error_string(e));
	(void)gfp_xdr_flush(conn);
	e = gfp_xdr_recv(conn, 1, &eof, "i?", &i);
	UT_CHECK(e == GFARM_ERRMSG_GFP_XDR_RECV_INVALID_FORMAT_CHARACTER,
	    "%s", gfarm_error_string(e));
	gfp_xdr_free(conn);
}

int
main(void)
{
	int size;

	for (size = 0; size <= MESSAGE_SIZE; size++)
		test_recv(size);
	test_encoding();
	test_all_formats();
	test_small_buffer();
	test_sized();
	test_invalid_format();
	return (ut_result());
}
