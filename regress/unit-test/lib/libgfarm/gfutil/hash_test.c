#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#include <gfarm/gfarm.h>

#include "hash.h"

#include "unit_test.h"

#define NKEYS	50

/* enter, look up, iterate and purge numbers in tables of various sizes */
static void
table(int size)
{
	struct gfarm_hash_table *t;
	struct gfarm_hash_entry *entry;
	struct gfarm_hash_iterator it;
	int i, r, created, visited[NKEYS] = { 0 };

	t = gfarm_hash_table_alloc(size, gfarm_hash_default,
	    gfarm_hash_key_equal_default);
	UT_CHECK(t != NULL, "size %d: no memory", size);
	if (t == NULL)
		return;
	gfarm_hash_iterator_begin(t, &it);
	UT_CHECK(gfarm_hash_iterator_is_end(&it), "size %d: not empty", size);
	UT_CHECK(gfarm_hash_iterator_access(&it) == NULL, "size %d", size);

	for (i = 0; i < NKEYS; i++) {
		UT_CHECK(gfarm_hash_lookup(t, &i, sizeof(i)) == NULL,
		    "size %d: %d is found", size, i);
		entry = gfarm_hash_enter(t, &i, sizeof(i), sizeof(int),
		    &created);
		UT_CHECK(entry != NULL && created, "size %d: enter %d", size,
		    i);
		if (entry == NULL)
			exit(ut_result());
		UT_CHECK(gfarm_hash_entry_key_length(entry) == sizeof(i) &&
		    memcmp(gfarm_hash_entry_key(entry), &i, sizeof(i)) == 0,
		    "size %d: the key of %d", size, i);
		UT_CHECK(gfarm_hash_entry_data_length(entry) == sizeof(int),
		    "size %d: the data length of %d", size, i);
		*(int *)gfarm_hash_entry_data(entry) = i * 10;
	}

	/* an existing entry is returned as is */
	for (i = 0; i < NKEYS; i++) {
		entry = gfarm_hash_enter(t, &i, sizeof(i), sizeof(int),
		    &created);
		UT_CHECK(entry != NULL && !created &&
		    entry == gfarm_hash_lookup(t, &i, sizeof(i)) &&
		    *(int *)gfarm_hash_entry_data(entry) == i * 10,
		    "size %d: %d exists", size, i);
	}

	for (i = 0; i < NKEYS; i += 2) {
		r = gfarm_hash_purge(t, &i, sizeof(i));
		UT_CHECK(r == 1, "size %d: purge %d", size, i);
		r = gfarm_hash_purge(t, &i, sizeof(i));
		UT_CHECK(r == 0, "size %d: purge %d again", size, i);
	}
	/* multiples of 3 are purged during the iteration */
	gfarm_hash_iterator_begin(t, &it);
	while (!gfarm_hash_iterator_is_end(&it)) {
		i = *(int *)gfarm_hash_entry_key(
		    gfarm_hash_iterator_access(&it));
		if (i < 0 || i >= NKEYS) {
			UT_CHECK(0, "size %d: unknown key %d", size, i);
			break;
		}
		visited[i]++;
		if (i % 3 == 0)
			UT_CHECK(gfarm_hash_iterator_purge(&it) == 1,
			    "size %d: purge %d", size, i);
		else
			gfarm_hash_iterator_next(&it);
	}
	UT_CHECK(gfarm_hash_iterator_purge(&it) == 0, "size %d: end", size);
	for (i = 0; i < NKEYS; i++) {
		UT_CHECK(visited[i] == i % 2, "size %d: %d is visited %d "
		    "times", size, i, visited[i]);
		entry = gfarm_hash_lookup(t, &i, sizeof(i));
		UT_CHECK((entry != NULL) == (i % 2 != 0 && i % 3 != 0),
		    "size %d: %d after purge", size, i);
	}

	i = 5;
	r = gfarm_hash_iterator_lookup(t, &i, sizeof(i), &it);
	UT_CHECK(r && *(int *)gfarm_hash_entry_key(
	    gfarm_hash_iterator_access(&it)) == 5, "size %d", size);
	i = 6;
	r = gfarm_hash_iterator_lookup(t, &i, sizeof(i), &it);
	UT_CHECK(!r, "size %d", size);
	gfarm_hash_table_free(t);
}

/* whether two keys are treated as the same key, by each kind of functions */
static void
key_types(int size)
{
	static const struct {
		const char *key1, *key2;
		int same, same_casefold;
	} tests[] = {
		{ "abc", "abc", 1, 1 },
		{ "abc", "aBC", 0, 1 },
		{ "abc", "abd", 0, 0 },
		{ "abc", "abcd", 0, 0 },
		{ "", "a", 0, 0 },
		{ "", "", 1, 1 },
		{ "a-1.example.com", "A-1.Example.Com", 0, 1 },
		/* the hash value must not be negative */
		{ "\x7f\x7f\x7f\x7f\x7f\x7f\x7f\x7f\x7f\x7f\x7f\x7f\x7f",
		  "\x7f\x7f\x7f\x7f\x7f\x7f\x7f\x7f\x7f\x7f\x7f\x7f\x7f",
		  1, 1 },
	};
	static const struct {
		const char *name;
		int (*hash)(const void *, int);
		int (*equal)(const void *, int, const void *, int);
		int is_pointer, is_casefold;
	} types[] = {
		{ "default", gfarm_hash_default,
		  gfarm_hash_key_equal_default, 0, 0 },
		{ "casefold", gfarm_hash_casefold,
		  gfarm_hash_key_equal_casefold, 0, 1 },
		{ "strptr", gfarm_hash_strptr,
		  gfarm_hash_key_equal_strptr, 1, 0 },
		{ "casefold_strptr", gfarm_hash_casefold_strptr,
		  gfarm_hash_key_equal_casefold_strptr, 1, 1 },
	};
	struct gfarm_hash_table *t;
	char key1[20], key2[20], *p1 = key1, *p2 = key2;
	const void *k1, *k2;
	int i, j, len1, len2, found;

	for (i = 0; i < GFARM_ARRAY_LENGTH(types); i++)
		for (j = 0; j < GFARM_ARRAY_LENGTH(tests); j++) {
			/* the addresses of the strings are different */
			strcpy(key1, tests[j].key1);
			strcpy(key2, tests[j].key2);
			k1 = types[i].is_pointer ? (void *)&p1 : key1;
			k2 = types[i].is_pointer ? (void *)&p2 : key2;
			len1 = types[i].is_pointer ? sizeof(p1) :
			    strlen(key1);
			len2 = types[i].is_pointer ? sizeof(p2) :
			    strlen(key2);
			t = gfarm_hash_table_alloc(size, types[i].hash,
			    types[i].equal);
			if (t == NULL ||
			    gfarm_hash_enter(t, k1, len1, 0, NULL) == NULL) {
				UT_CHECK(0, "no memory");
				return;
			}
			found = gfarm_hash_lookup(t, k2, len2) != NULL;
			UT_CHECK(found == (types[i].is_casefold ?
			    tests[j].same_casefold : tests[j].same),
			    "%s: <%s> and <%s>: %d", types[i].name, key1,
			    key2, found);
			gfarm_hash_table_free(t);
		}
}

int
main(void)
{
	table(1);	/* all keys are in the same bucket */
	table(7);
	table(1009);
	key_types(1);	/* always compare the keys */
	key_types(101);
	return (ut_result());
}
