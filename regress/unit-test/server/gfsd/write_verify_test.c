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

/* the oldest modification time, which is reported to gfmd */
static void
modification_times(void)
{
	static const struct {
		gfarm_uint64_t add, remove;	/* 0: nothing */
		gfarm_uint64_t oldest;
	} tests[] = {
		{ 300, 0, 300 },
		{ 100, 0, 100 },
		{ 200, 0, 100 },
		{ 100, 0, 100 },	/* three files in total */
		{ 100, 0, 100 },
		{ (gfarm_uint64_t)1 << 32, 0, 100 },
		{ 0, 100, 100 },	/* two files are left */
		{ 0, 100, 100 },
		{ 0, 100, 200 },
		{ 0, 300, 200 },
		{ 50, 0, 50 },
		{ 0, 50, 200 },
		{ 0, 200, (gfarm_uint64_t)1 << 32 },
		{ 0, (gfarm_uint64_t)1 << 32, 0 },	/* empty */
		{ 400, 0, 400 },
	};
	struct write_verify_mtime_rec *rec;
	int i;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		if (tests[i].add != 0)
			mtime_rec_add(tests[i].add);
		if (tests[i].remove != 0) {
			rec = mtime_rec_find(tests[i].remove);
			UT_CHECK(rec != NULL, "#%d: %lld isn't found", i,
			    (long long)tests[i].remove);
			if (rec != NULL)
				mtime_rec_remove(rec);
		}
		rec = mtime_rec_oldest();
		UT_CHECK((rec == NULL ? 0 : rec->mtime) == tests[i].oldest,
		    "#%d: %lld", i,
		    rec == NULL ? 0LL : (long long)rec->mtime);
	}
	UT_CHECK(mtime_rec_find(100) == NULL, "already removed");
	mtime_tree_free();
	UT_CHECK(mtime_rec_oldest() == NULL, "not empty");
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

	modification_times();
	return (ut_result());
}
