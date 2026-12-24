#include "write_verify.c"

#include "unit_test.h"

static gfarm_int64_t next_in, next_out;

static void
enqueue(int n)
{
	struct write_verify_entry entry;

	memset(&entry, 0, sizeof(entry));
	while (--n >= 0) {
		entry.req.ino = next_in++;
		ringbuf_enqueue(&entry);
	}
}

static void
dequeue(int n)
{
	struct write_verify_entry entry;

	while (--n >= 0) {
		ringbuf_dequeue(&entry);
		UT_CHECK(entry.req.ino == next_out, "%lld, expected %lld",
		    (long long)entry.req.ino, (long long)next_out);
		next_out++;
	}
}

int
main(void)
{
	UT_CHECK(ringbuf_is_empty(), "initial state");

	/* make the head not zero, to let the entries wrap around */
	enqueue(RINGBUF_INITIAL_SIZE - 10);
	dequeue(RINGBUF_INITIAL_SIZE - 20);
	enqueue(RINGBUF_INITIAL_SIZE - 10);
	UT_CHECK(ringbuf_size == RINGBUF_INITIAL_SIZE, "%zd", ringbuf_size);

	/* the order must be kept, even if the wrapped buffer is expanded */
	enqueue(RINGBUF_INITIAL_SIZE * 2);
	UT_CHECK(ringbuf_size == RINGBUF_INITIAL_SIZE * 4, "%zd",
	    ringbuf_size);
	dequeue(ringbuf_n_entries);
	UT_CHECK(ringbuf_is_empty() && next_in == next_out, "%lld, %lld",
	    (long long)next_in, (long long)next_out);

	ringbuf_free();
	return (ut_result());
}
