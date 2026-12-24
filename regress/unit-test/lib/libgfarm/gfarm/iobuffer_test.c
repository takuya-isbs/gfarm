#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#include <gfarm/gfarm.h>

#include "crc32.h"
#include "iobuffer.h"

#include "unit_test.h"

#define BUFSIZE		8
#define DATA		"0123456789abcdefghijklmnopqrstuvwxyz"
#define DATA_SIZE	((int)sizeof(DATA) - 1)

/* the peer of the buffer.  only "chunk" bytes are transferred at once */
struct peer {
	char data[100];
	int length, offset, chunk;
	int calls, closed;
};

static int
peer_read(struct gfarm_iobuffer *b, void *cookie, int fd, void *data, int len)
{
	struct peer *p = cookie;

	p->calls++;
	if (len > p->chunk)
		len = p->chunk;
	if (len > p->length - p->offset)
		len = p->length - p->offset;
	memcpy(data, p->data + p->offset, len);
	p->offset += len;
	return (len);
}

static int
peer_write(struct gfarm_iobuffer *b, void *cookie, int fd, void *data,
	int len)
{
	struct peer *p = cookie;

	p->calls++;
	if (len > p->chunk)
		len = p->chunk;
	if (len > (int)sizeof(p->data) - p->length)
		len = sizeof(p->data) - p->length;
	memcpy(p->data + p->length, data, len);
	p->length += len;
	return (len);
}

static int
peer_error(struct gfarm_iobuffer *b, void *cookie, int fd, void *data,
	int len)
{
	((struct peer *)cookie)->calls++;
	gfarm_iobuffer_set_error(b, GFARM_ERR_INPUT_OUTPUT);
	return (-1);
}

static void
peer_close(struct gfarm_iobuffer *b, void *cookie, int fd)
{
	((struct peer *)cookie)->closed++;
}

static struct gfarm_iobuffer *
new_buffer(struct peer *p, int chunk, int length)
{
	struct gfarm_iobuffer *b = gfarm_iobuffer_alloc(BUFSIZE);

	memset(p, 0, sizeof(*p));
	memcpy(p->data, DATA, length);
	p->length = length;
	p->chunk = chunk;
	if (b == NULL) {
		UT_CHECK(0, "no memory");
		exit(ut_result());
	}
	gfarm_iobuffer_set_read_timeout(b, peer_read, p, -1);
	gfarm_iobuffer_set_read_notimeout(b, peer_read, p, -1);
	gfarm_iobuffer_set_write_timeout(b, peer_write, p, -1);
	gfarm_iobuffer_set_write_notimeout(b, peer_write, p, -1);
	gfarm_iobuffer_set_write_close(b, peer_close);
	return (b);
}

/* data are transferred as is, regardless of the sizes */
static void
sizes(void)
{
	static const int chunks[] = { 1, 3, BUFSIZE, 100 };
	struct gfarm_iobuffer *b;
	struct peer p;
	char data[DATA_SIZE + 1];
	int i, size, len, n, r;

	for (i = 0; i < GFARM_ARRAY_LENGTH(chunks); i++)
		for (size = 1; size <= DATA_SIZE; size++) {
			b = new_buffer(&p, chunks[i], 0);
			for (n = 0; n < DATA_SIZE; n += len) {
				len = size < DATA_SIZE - n ?
				    size : DATA_SIZE - n;
				r = gfarm_iobuffer_put_write(b, DATA + n, len,
				    1);
				UT_CHECK(r == len, "chunk %d, size %d: put %d",
				    chunks[i], size, r);
			}
			gfarm_iobuffer_flush_write(b, 1);
			UT_CHECK(p.length == DATA_SIZE &&
			    memcmp(p.data, DATA, DATA_SIZE) == 0,
			    "chunk %d, size %d: write <%.*s>", chunks[i],
			    size, p.length, p.data);
			UT_CHECK(gfarm_iobuffer_empty(b),
			    "chunk %d, size %d", chunks[i], size);
			gfarm_iobuffer_free(b);

			b = new_buffer(&p, chunks[i], DATA_SIZE);
			memset(data, 0, sizeof(data));
			for (n = 0; n < DATA_SIZE; n += r) {
				len = size < DATA_SIZE - n ?
				    size : DATA_SIZE - n;
				r = gfarm_iobuffer_get_read_x(b, data + n,
				    len, 0, 1);
				UT_CHECK(r == len, "chunk %d, size %d: get %d",
				    chunks[i], size, r);
				if (r <= 0)
					break;
			}
			UT_CHECK(strcmp(data, DATA) == 0,
			    "chunk %d, size %d: read <%s>", chunks[i], size,
			    data);
			gfarm_iobuffer_free(b);
		}
}

static void
status(void)
{
	struct gfarm_iobuffer *b;
	struct peer p;
	char data[BUFSIZE];
	int r;

	/* not written until the buffer is full */
	b = new_buffer(&p, 100, 0);
	UT_CHECK(gfarm_iobuffer_get_size(b) == BUFSIZE, "size");
	UT_CHECK(gfarm_iobuffer_empty(b), "initially empty");
	UT_CHECK(gfarm_iobuffer_is_readable(b), "initially readable");
	UT_CHECK(!gfarm_iobuffer_is_writable(b), "nothing to write");
	gfarm_iobuffer_put_write(b, DATA, BUFSIZE - 1, 1);
	UT_CHECK(p.calls == 0 && gfarm_iobuffer_is_writable(b) &&
	    gfarm_iobuffer_avail_length(b) == BUFSIZE - 1, "%d calls, %d",
	    p.calls, gfarm_iobuffer_avail_length(b));
	gfarm_iobuffer_put_write(b, DATA, 1, 1);
	UT_CHECK(p.length == BUFSIZE && gfarm_iobuffer_empty(b), "%d",
	    p.length);
	gfarm_iobuffer_free(b);

	/* "just" does not read more than requested */
	b = new_buffer(&p, 100, DATA_SIZE);
	r = gfarm_iobuffer_get_read_x(b, data, 3, 1, 1);
	UT_CHECK(r == 3 && p.offset == 3, "%d, %d", r, p.offset);
	r = gfarm_iobuffer_get_read_x(b, data, 3, 0, 1);
	UT_CHECK(r == 3 && p.offset == 3 + BUFSIZE, "%d, %d", r, p.offset);
	UT_CHECK(memcmp(data, DATA + 3, 3) == 0, "%.3s", data);
	/* "partial" returns only the contents of the buffer */
	r = gfarm_iobuffer_get_read_partial_x(b, data, BUFSIZE, 0, 1);
	UT_CHECK(r == BUFSIZE - 3 && memcmp(data, DATA + 6, r) == 0, "%d", r);
	/* skip */
	r = gfarm_iobuffer_purge_read_x(b, 10, 1, 1);
	UT_CHECK(r == 10 && p.offset == 3 + BUFSIZE + 10, "%d, %d", r,
	    p.offset);
	gfarm_iobuffer_free(b);

	/* the write side is closed, after all data are taken */
	b = new_buffer(&p, 100, 5);
	r = gfarm_iobuffer_get_read_x(b, data, 6, 0, 1);
	UT_CHECK(r == 5, "short read: %d", r);
	UT_CHECK(gfarm_iobuffer_is_read_eof(b) && gfarm_iobuffer_is_eof(b) &&
	    gfarm_iobuffer_is_write_eof(b) && !gfarm_iobuffer_is_readable(b) &&
	    !gfarm_iobuffer_is_writable(b) && p.closed == 1,
	    "EOF: closed %d", p.closed);
	UT_CHECK(gfarm_iobuffer_get_error(b) == 0, "EOF isn't an error");
	gfarm_iobuffer_free(b);

	b = new_buffer(&p, 100, 0);
	gfarm_iobuffer_put_write(b, DATA, 3, 1);
	gfarm_iobuffer_set_read_eof(b);
	UT_CHECK(!gfarm_iobuffer_is_eof(b) && !gfarm_iobuffer_is_readable(b),
	    "data are left at EOF");
	r = gfarm_iobuffer_purge(b, NULL);
	UT_CHECK(r == 3 && gfarm_iobuffer_is_eof(b) &&
	    gfarm_iobuffer_is_writable(b) && p.closed == 0, "%d, closed %d",
	    r, p.closed);
	r = gfarm_iobuffer_purge(b, NULL);
	UT_CHECK(r == 0 && !gfarm_iobuffer_is_writable(b) && p.closed == 1,
	    "%d, closed %d", r, p.closed);
	gfarm_iobuffer_free(b);
}

static void
errors(void)
{
	struct gfarm_iobuffer *b;
	struct peer p;
	char data[BUFSIZE];
	int r;

	b = new_buffer(&p, 100, 0);
	gfarm_iobuffer_set_write_timeout(b, peer_error, &p, -1);
	gfarm_iobuffer_put_write(b, DATA, 3, 1);
	UT_CHECK(gfarm_iobuffer_get_error(b) == 0, "not written yet");
	gfarm_iobuffer_flush_write(b, 1);	/* must not be repeated */
	UT_CHECK(gfarm_iobuffer_get_error(b) == GFARM_ERR_INPUT_OUTPUT &&
	    p.calls == 1, "%d, %d calls", gfarm_iobuffer_get_error(b),
	    p.calls);
	gfarm_iobuffer_free(b);

	/* larger than the buffer */
	b = new_buffer(&p, 100, 0);
	gfarm_iobuffer_set_write_timeout(b, peer_error, &p, -1);
	r = gfarm_iobuffer_put_write(b, DATA, BUFSIZE + 1, 1);
	UT_CHECK(r == 0 && gfarm_iobuffer_get_error(b) ==
	    GFARM_ERR_INPUT_OUTPUT, "%d, %d", r, gfarm_iobuffer_get_error(b));
	gfarm_iobuffer_free(b);

	b = new_buffer(&p, 100, DATA_SIZE);
	gfarm_iobuffer_set_read_timeout(b, peer_error, &p, -1);
	r = gfarm_iobuffer_get_read_x(b, data, 3, 0, 1);
	UT_CHECK(r == 0 && gfarm_iobuffer_get_error(b) ==
	    GFARM_ERR_INPUT_OUTPUT && !gfarm_iobuffer_is_read_eof(b),
	    "%d, %d", r, gfarm_iobuffer_get_error(b));
	gfarm_iobuffer_free(b);
}

/* these are used for the journal of gfmd */
static void
ahead(void)
{
	struct gfarm_iobuffer *b;
	struct peer p;
	char data[DATA_SIZE];
	gfarm_uint32_t crc;
	int r, err = 0;

	b = new_buffer(&p, 5, DATA_SIZE);
	gfarm_iobuffer_set_read_auto_expansion(b, 1);
	r = gfarm_iobuffer_read_ahead(b, 20);	/* larger than the buffer */
	UT_CHECK(r == 20 && gfarm_iobuffer_avail_length(b) == 20 &&
	    gfarm_iobuffer_get_size(b) >= 20, "%d, %d", r,
	    gfarm_iobuffer_avail_length(b));
	r = gfarm_iobuffer_read_ahead(b, 10);	/* already read */
	UT_CHECK(r == 20 && p.offset == 20, "%d, %d", r, p.offset);
	/* the data are left in the buffer */
	r = gfarm_iobuffer_get_read_x_ahead(b, data, 4, 1, 1, 7, &err);
	UT_CHECK(r == 4 && memcmp(data, DATA + 7, 4) == 0 &&
	    gfarm_iobuffer_avail_length(b) == 20, "%d <%.4s>", r, data);
	crc = gfarm_iobuffer_calc_crc32(b, 0, 2, 9, 1);
	UT_CHECK(crc == gfarm_crc32(0, DATA + 2, 9), "%08x", (int)crc);
	r = gfarm_iobuffer_get_read_x(b, data, 20, 1, 1);
	UT_CHECK(r == 20 && memcmp(data, DATA, 20) == 0, "%d", r);
	r = gfarm_iobuffer_read_ahead(b, 100);
	UT_CHECK(r == DATA_SIZE - 20 && gfarm_iobuffer_is_read_eof(b), "%d",
	    r);
	gfarm_iobuffer_free(b);

	/* not written during pindown, even if the buffer is full */
	b = new_buffer(&p, 100, 0);
	gfarm_iobuffer_put_write(b, DATA, 3, 1);
	gfarm_iobuffer_begin_pindown(b);
	gfarm_iobuffer_put_write(b, DATA + 3, 5, 1);
	gfarm_iobuffer_put_write(b, DATA + 8, 12, 1);
	UT_CHECK(p.calls == 0 && gfarm_iobuffer_avail_length(b) == 20,
	    "%d calls, %d", p.calls, gfarm_iobuffer_avail_length(b));
	/* the offset is from the end */
	crc = gfarm_iobuffer_calc_crc32(b, 0, -17, 17, 0);
	UT_CHECK(crc == gfarm_crc32(0, DATA + 3, 17), "%08x", (int)crc);
	gfarm_iobuffer_end_pindown(b);
	gfarm_iobuffer_flush_write(b, 1);
	UT_CHECK(p.length == 20 && memcmp(p.data, DATA, 20) == 0, "%d",
	    p.length);
	gfarm_iobuffer_free(b);
}

int
main(void)
{
	sizes();
	status();
	errors();
	ahead();
	return (ut_result());
}
