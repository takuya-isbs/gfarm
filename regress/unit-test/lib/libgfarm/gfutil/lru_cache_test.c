#include <pthread.h>
#include <string.h>
#include <sys/types.h>

#include <gfarm/gfarm.h>

#include "lru_cache.h"
#include "thrsubr.h"

#include "unit_test.h"

#define N	5

static struct gfarm_lru_cache cache;
static struct gfarm_lru_entry entries[N];
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

/* entries are recorded as "0", "1", ... */
struct record {
	char purged[N + 1], disposed[N + 1];
};

static void
append(char *s, struct gfarm_lru_entry *entry)
{
	size_t len = strlen(s);

	if (len < N) {
		s[len] = '0' + (entry - entries);
		s[len + 1] = '\0';
	}
}

/* the mutex has to be held only here */
static void
purge_entry(struct gfarm_lru_entry *entry, void *closure)
{
	UT_CHECK(pthread_mutex_trylock(&mutex) != 0, "mutex is not held");
	append(((struct record *)closure)->purged, entry);
}

static void
dispose_entry(struct gfarm_lru_entry *entry, void *closure)
{
	int locked = pthread_mutex_trylock(&mutex) == 0;

	UT_CHECK(locked, "mutex is held");
	if (locked)
		pthread_mutex_unlock(&mutex);
	append(((struct record *)closure)->disposed, entry);
}

/* the cached entries from the most recently used one to the least one */
static void
check_list(const char *name, const char *expected, int free_entries)
{
	char list[N + 1] = "", reverse[N + 1] = "";
	struct gfarm_lru_entry *e;
	size_t i, len;

	for (e = cache.list_head.next; e != &cache.list_head; e = e->next)
		append(list, e);
	for (e = cache.list_head.prev; e != &cache.list_head; e = e->prev)
		append(reverse, e);
	UT_CHECK(strcmp(list, expected) == 0, "%s: <%s>", name, list);
	len = strlen(expected);
	UT_CHECK(strlen(reverse) == len, "%s: reverse <%s>", name, reverse);
	for (i = 0; i < len; i++)
		UT_CHECK(reverse[i] == expected[len - 1 - i],
		    "%s: reverse <%s>", name, reverse);
	UT_CHECK(cache.free_cached_entries == free_entries,
	    "%s: %d free entries", name, cache.free_cached_entries);
}

static void
gc(const char *name, int free_target, const char *expected)
{
	struct record r = { "", "" };

	pthread_mutex_lock(&mutex);
	gfarm_lru_cache_gc(&cache, free_target, purge_entry, dispose_entry,
	    &r, "entry", &mutex, "mutex");
	pthread_mutex_unlock(&mutex);
	UT_CHECK(strcmp(r.purged, expected) == 0, "%s: purged <%s>", name,
	    r.purged);
	UT_CHECK(strcmp(r.disposed, expected) == 0, "%s: disposed <%s>", name,
	    r.disposed);
}

int
main(void)
{
	int i, r;

	gfarm_lru_cache_init(&cache);
	check_list("empty", "", 0);
	gc("empty", 0, "");

	for (i = 0; i < 4; i++)
		gfarm_lru_cache_add_entry(&cache, &entries[i]);
	check_list("added entries are occupied", "3210", 0);
	gc("occupied entries are not purged", 0, "");

	gfarm_lru_cache_access_entry(&cache, &entries[1]);
	check_list("accessed entry is the most recent one", "1320", 0);

	/* 0 is occupied by two */
	gfarm_lru_cache_addref_entry(&cache, &entries[0]);
	check_list("addref is an access", "0132", 0);
	r = gfarm_lru_cache_delref_entry(&cache, &entries[0]);
	UT_CHECK(r == 0, "still occupied");
	check_list("still occupied", "0132", 0);

	for (i = 0; i < 4; i++) {
		r = gfarm_lru_cache_delref_entry(&cache, &entries[i]);
		UT_CHECK(r == 1, "#%d isn't occupied", i);
	}
	check_list("free entries are still cached", "0132", 4);

	gfarm_lru_cache_addref_entry(&cache, &entries[2]);
	check_list("free entry is used again", "2013", 3);
	gfarm_lru_cache_addref_entry(&cache, &entries[3]);
	gfarm_lru_cache_access_entry(&cache, &entries[0]);
	gfarm_lru_cache_access_entry(&cache, &entries[1]);
	check_list("before gc", "1032", 2);
	gc("the target is satisfied", 2, "");
	gc("the least recently used free entry", 1, "0");
	check_list("after gc", "132", 1);
	gc("all free entries", 0, "1");
	check_list("only occupied entries are left", "32", 0);

	/* an occupied entry which is already purged is not cached */
	gfarm_lru_cache_purge_entry(&entries[3]);
	check_list("purged", "2", 0);
	gfarm_lru_cache_addref_entry(&cache, &entries[3]);
	check_list("addref of purged entry", "2", 0);
	r = gfarm_lru_cache_delref_entry(&cache, &entries[3]);
	UT_CHECK(r == 0, "purged entry is occupied");
	r = gfarm_lru_cache_delref_entry(&cache, &entries[3]);
	UT_CHECK(r == 1, "purged entry isn't occupied");
	check_list("delref of purged entry", "2", 0);
	gfarm_lru_init_uncached_entry(&entries[4]);
	r = gfarm_lru_cache_delref_entry(&cache, &entries[4]);
	UT_CHECK(r == 1, "uncached entry");
	check_list("uncached entry", "2", 0);

	gfarm_lru_cache_link_entry_tail(&cache, &entries[4]);
	check_list("tail", "24", 0);
	return (ut_result());
}
