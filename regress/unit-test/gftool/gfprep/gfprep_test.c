#define main gfprep_main
#include "gfprep.c"
#undef main

#include "unit_test.h"

/*
 * the order of hosts
 */

enum { SRC, DISK_AVAIL, DST };

/* the host which has to be used first is hosts[expected] */
static void
host_order(void)
{
	static const struct {
		const char *name;
		int order;
		struct {
			int n_using, max_rw;
			gfarm_uint64_t disk_avail;
			long long count_write;
		} hosts[3];
		int expected;
	} tests[] = {
		{ "less used source", SRC,
		  { { 2, 4, 0, 0 }, { 1, 4, 0, 0 }, { 3, 4, 0, 0 } }, 1 },
		{ "the ratio is used instead of the number", SRC,
		  { { 1, 2, 0, 0 }, { 1, 1, 0, 0 }, { 3, 8, 0, 0 } }, 2 },
		{ "idle source", SRC,
		  { { 1, 64, 0, 0 }, { 1, 32, 0, 0 }, { 0, 1, 0, 0 } }, 2 },
		{ "the largest space", DISK_AVAIL,
		  { { 0, 1, 10, 0 }, { 0, 1, 30, 0 }, { 0, 1, 20, 0 } }, 1 },
		{ "the difference is larger than 32bit", DISK_AVAIL,
		  { { 0, 1, 1, 0 }, { 0, 1, (gfarm_uint64_t)1 << 32, 0 },
		    { 0, 1, (gfarm_uint64_t)1 << 63, 0 } }, 2 },
		{ "less written destination", DST,
		  { { 0, 1, 0, 5 }, { 0, 1, 0, 3 }, { 0, 1, 0, 4 } }, 1 },
		{ "difference of the count is larger than 32bit", DST,
		  { { 0, 1, 0, 1LL << 33 }, { 0, 1, 0, 1LL << 32 },
		    { 0, 1, 0, 1 } }, 2 },
	};
	struct gfprep_host_info hosts[3], *array[3];
	int i, j;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		memset(hosts, 0, sizeof(hosts));
		for (j = 0; j < 3; j++) {
			hosts[j].n_using = tests[i].hosts[j].n_using;
			hosts[j].max_rw = tests[i].hosts[j].max_rw;
			hosts[j].disk_avail = tests[i].hosts[j].disk_avail;
			hosts[j].count_write = tests[i].hosts[j].count_write;
			array[j] = &hosts[j];
		}
		switch (tests[i].order) {
		case SRC:
			gfprep_host_info_array_sort_for_src(3, array);
			break;
		case DISK_AVAIL:
			gfprep_host_info_array_sort_by_disk_avail(3, array);
			break;
		case DST:
			gfprep_host_info_array_sort_for_dst(3, array);
			break;
		}
		UT_CHECK(array[0] == &hosts[tests[i].expected],
		    "%s: #%d", tests[i].name, (int)(array[0] - hosts));
	}
}

/*
 * the assignment of files to the nodes.
 * one host consists of max_rw nodes.
 */

#define MAX_HOSTS	3
#define MAX_FILES	6

static char *host_names[MAX_HOSTS] = { "host0", "host1", "host2" };

struct file {
	gfarm_off_t size;
	const char *hosts;	/* indexes of the hosts, e.g. "02" */
};

/* gfarm_hash_table of gfprep_host_info */
static struct gfarm_hash_table *
hosts_enter(struct gfprep_host_info *hosts, const int *max_rw)
{
	struct gfarm_hash_table *hash;
	struct gfarm_hash_entry *he;
	int i;

	hash = gfarm_hash_table_alloc(HOSTHASH_SIZE,
	    gfarm_hash_casefold_strptr, gfarm_hash_key_equal_casefold_strptr);
	if (hash == NULL)
		abort();
	memset(hosts, 0, sizeof(*hosts) * MAX_HOSTS);
	for (i = 0; i < MAX_HOSTS; i++) {
		if (max_rw[i] == 0) /* not a source */
			continue;
		hosts[i].hostname = host_names[i];
		hosts[i].max_rw = max_rw[i];
		he = gfarm_hash_enter(hash, &hosts[i].hostname, sizeof(char *),
		    sizeof(struct gfprep_host_info *), NULL);
		if (he == NULL)
			abort();
		*(struct gfprep_host_info **)gfarm_hash_entry_data(he) =
		    &hosts[i];
	}
	return (hash);
}

static int
files_init(const struct file *files, gfarm_dirtree_entry_t *ents,
	char *copies[][MAX_HOSTS], gfarm_dirtree_entry_t **array)
{
	int i, j;

	memset(ents, 0, sizeof(*ents) * MAX_FILES);
	for (i = 0; i < MAX_FILES && files[i].hosts != NULL; i++) {
		ents[i].src_size = files[i].size;
		ents[i].src_ncopy = strlen(files[i].hosts);
		for (j = 0; j < ents[i].src_ncopy; j++)
			copies[i][j] = host_names[files[i].hosts[j] - '0'];
		ents[i].src_copy = copies[i];
		array[i] = &ents[i];
	}
	return (i);
}

static struct gfprep_nodes *
nodes_lookup(struct gfarm_hash_table *hash, int host)
{
	struct gfarm_hash_entry *he = gfarm_hash_lookup(hash,
	    &host_names[host], sizeof(char *));

	return (he == NULL ? NULL : gfarm_hash_entry_data(he));
}

/* the order in which files are assigned */
static void
file_order(void)
{
	/* hosts are used only to count the replicas */
	static const struct file files[] = {
		{ 10, "01" }, { 5, "0" }, { 30, "012" }, { 20, "01" },
		{ 7, "0" }, { 0, NULL }
	};
	/* files which have less replicas and larger files are prior */
	static const int greedy[] = { 4, 1, 3, 0, 2 };
	static const int by_size[] = { 2, 3, 0, 4, 1 };
	gfarm_dirtree_entry_t ents[MAX_FILES], *array[MAX_FILES];
	char *copies[MAX_FILES][MAX_HOSTS];
	int i, n = files_init(files, ents, copies, array);

	gfprep_greedy_sort(n, array);
	for (i = 0; i < n; i++)
		UT_CHECK(array[i] == &ents[greedy[i]], "greedy %d: #%d", i,
		    (int)(array[i] - ents));
	gfprep_bad_sort(n, array);
	for (i = 0; i < n; i++)
		UT_CHECK(array[i] == &ents[greedy[n - 1 - i]], "bad %d: #%d",
		    i, (int)(array[i] - ents));
	qsort(array, n, sizeof(array[0]), gfprep_file_compare);
	for (i = 0; i < n; i++)
		UT_CHECK(array[i] == &ents[by_size[i]], "size %d: #%d", i,
		    (int)(array[i] - ents));
}

static void
greedy_assign(void)
{
	static const struct {
		const char *name;
		int openfile_cost;
		int max_rw[MAX_HOSTS]; /* 0: not a source */
		struct file files[MAX_FILES + 1];
		/* sorted costs of the nodes in each host. -1: no node */
		gfarm_int64_t costs[MAX_HOSTS][2];
	} tests[] = {
		{ "only one host has each file", 0, { 1, 1, 1 },
		  { { 10, "0" }, { 20, "1" }, { 30, "1" } },
		  { { 10, -1 }, { 50, -1 }, { -1, -1 } } },
		{ "less loaded host is selected", 0, { 1, 1, 1 },
		  { { 10, "0" }, { 5, "01" }, { 6, "01" }, { 3, "01" } },
		  { { 13, -1 }, { 11, -1 }, { -1, -1 } } },
		{ "all hosts are used", 0, { 1, 1, 1 },
		  { { 10, "012" }, { 9, "012" }, { 8, "012" },
		    { 7, "012" } },
		  { { 10, -1 }, { 9, -1 }, { 15, -1 } } },
		{ "nodes in a host are used", 0, { 2, 0, 0 },
		  { { 10, "0" }, { 6, "0" }, { 5, "0" } },
		  { { 10, 11 }, { -1, -1 }, { -1, -1 } } },
		{ "a host which isn't a source is ignored", 0, { 1, 0, 1 },
		  { { 10, "01" }, { 20, "12" }, { 30, "1" } },
		  { { 10, -1 }, { -1, -1 }, { 20, -1 } } },
		{ "the cost of open is added", 100, { 1, 1, 0 },
		  { { 150, "0" }, { 1, "01" }, { 1, "01" }, { 1, "01" } },
		  { { 250, -1 }, { 303, -1 }, { -1, -1 } } },
		{ "empty files are balanced by the cost of open", 1,
		  { 1, 1, 0 },
		  { { 0, "01" }, { 0, "01" }, { 0, "01" }, { 0, "01" } },
		  { { 2, -1 }, { 2, -1 }, { -1, -1 } } },
		{ "larger than 32bit", 0, { 1, 1, 0 },
		  { { (gfarm_off_t)1 << 40, "0" }, { 1, "01" } },
		  { { (gfarm_int64_t)1 << 40, -1 }, { 1, -1 }, { -1, -1 } } },
	};
	struct gfarm_hash_table *hash_hosts, *hash_nodes;
	struct gfprep_host_info hosts[MAX_HOSTS];
	gfarm_dirtree_entry_t ents[MAX_FILES], *array[MAX_FILES];
	char *copies[MAX_FILES][MAX_HOSTS];
	struct gfprep_nodes *nodes;
	gfarm_int64_t costs[2], c;
	gfarm_error_t e;
	int i, j, n;

	for (i = 0; i < GFARM_ARRAY_LENGTH(tests); i++) {
		opt.openfile_cost = tests[i].openfile_cost;
		hash_hosts = hosts_enter(hosts, tests[i].max_rw);
		hash_nodes = gfarm_hash_table_alloc(HOSTHASH_SIZE,
		    gfarm_hash_casefold_strptr,
		    gfarm_hash_key_equal_casefold_strptr);
		n = files_init(tests[i].files, ents, copies, array);
		e = gfprep_greedy_nodes_assign(hash_nodes, hash_hosts, n,
		    array);
		UT_CHECK(e == GFARM_ERR_NO_ERROR, "%s: %s", tests[i].name,
		    gfarm_error_string(e));

		for (j = 0; j < MAX_HOSTS; j++) {
			nodes = nodes_lookup(hash_nodes, j);
			costs[0] = nodes == NULL ? -1 :
			    (gfarm_int64_t)nodes->nodes[0].cost;
			costs[1] = nodes == NULL || nodes->n_nodes < 2 ? -1 :
			    (gfarm_int64_t)nodes->nodes[1].cost;
			if (costs[1] != -1 && costs[0] > costs[1]) {
				c = costs[0];
				costs[0] = costs[1];
				costs[1] = c;
			}
			UT_CHECK(costs[0] == tests[i].costs[j][0] &&
			    costs[1] == tests[i].costs[j][1],
			    "%s: %s: %lld %lld", tests[i].name, host_names[j],
			    (long long)costs[0], (long long)costs[1]);
		}
		gfprep_hash_host_to_nodes_free(hash_nodes);
		gfarm_hash_table_free(hash_hosts);
	}
	opt.openfile_cost = 0;
}

/* every file has to be read from a host which has the file only once */
static void
greedy_assign_files(void)
{
	static const int max_rw[MAX_HOSTS] = { 2, 1, 2 };
	static const struct file files[] = {
		{ 10, "0" }, { 5, "01" }, { 30, "12" }, { 20, "012" },
		{ 7, "2" }, { 0, "1" },
	};
	struct gfarm_hash_table *hash_hosts, *hash_nodes;
	struct gfprep_host_info hosts[MAX_HOSTS];
	gfarm_dirtree_entry_t ents[MAX_FILES], *array[MAX_FILES], *ent;
	char *copies[MAX_FILES][MAX_HOSTS];
	struct gfprep_nodes *nodes;
	int i, j, k, n, assigned[MAX_FILES] = { 0 };

	hash_hosts = hosts_enter(hosts, max_rw);
	hash_nodes = gfarm_hash_table_alloc(HOSTHASH_SIZE,
	    gfarm_hash_casefold_strptr, gfarm_hash_key_equal_casefold_strptr);
	n = files_init(files, ents, copies, array);
	(void)gfprep_bad_nodes_assign(hash_nodes, hash_hosts, n, array);
	for (i = 0; i < MAX_HOSTS; i++) {
		nodes = nodes_lookup(hash_nodes, i);
		UT_CHECK(nodes != NULL && nodes->n_nodes == max_rw[i],
		    "%s: %d nodes", host_names[i],
		    nodes == NULL ? 0 : nodes->n_nodes);
		if (nodes == NULL)
			continue;
		for (j = 0; j < nodes->n_nodes; j++)
			for (k = 0; k < gfarm_list_length(
			    &nodes->nodes[j].flist); k++) {
				ent = gfarm_list_elem(&nodes->nodes[j].flist,
				    k);
				assigned[ent - ents]++;
				UT_CHECK(strchr(files[ent - ents].hosts,
				    '0' + i) != NULL, "file #%d on %s",
				    (int)(ent - ents), host_names[i]);
			}
	}
	for (i = 0; i < n; i++)
		UT_CHECK(assigned[i] == 1, "file #%d: %d times", i,
		    assigned[i]);
	gfprep_hash_host_to_nodes_free(hash_nodes);
	gfarm_hash_table_free(hash_hosts);
}

/* the nodes are assigned to the connections in descending order of cost */
static void
connections_assign(void)
{
	static const struct {
		const char *name;
		int n_conns;
		struct file files[MAX_FILES + 1];
		gfarm_uint64_t costs[4]; /* ascending order */
	} tests[] = {
		{ "one connection", 1,
		  { { 5, "0" }, { 3, "1" }, { 4, "2" } }, { 12 } },
		/* the order of the hosts in the hash table doesn't matter */
		{ "two connections, host0 is the largest", 2,
		  { { 7, "0" }, { 5, "1" }, { 3, "2" } }, { 7, 8 } },
		{ "two connections, host1 is the largest", 2,
		  { { 3, "0" }, { 7, "1" }, { 5, "2" } }, { 7, 8 } },
		{ "two connections, host2 is the largest", 2,
		  { { 5, "0" }, { 3, "1" }, { 7, "2" } }, { 7, 8 } },
		{ "less nodes than connections", 4,
		  { { 3, "0" }, { 7, "1" }, { 5, "2" } }, { 0, 3, 5, 7 } },
	};
	static const int max_rw[MAX_HOSTS] = { 1, 1, 1 };
	/* more than the initial size of the array of nodes */
	static const int large_max_rw[MAX_HOSTS] = { 10, 10, 10 };
	static const struct file large_files[] = {
		{ 3, "0" }, { 2, "1" }, { 1, "2" }, { 0, NULL }
	};
	struct gfarm_hash_table *hash_hosts, *hash_nodes;
	struct gfprep_host_info hosts[MAX_HOSTS];
	gfarm_dirtree_entry_t ents[MAX_FILES], *array[MAX_FILES];
	char *copies[MAX_FILES][MAX_HOSTS];
	struct gfprep_connection *conns;
	gfarm_error_t e;
	int i, j, n, is_large;

	/* there isn't any node */
	hash_nodes = gfarm_hash_table_alloc(HOSTHASH_SIZE,
	    gfarm_hash_casefold_strptr, gfarm_hash_key_equal_casefold_strptr);
	conns = (void *)&conns;
	e = gfprep_connections_assign(hash_nodes, 2, &conns);
	UT_CHECK(e == GFARM_ERR_NO_ERROR && conns == NULL, "%s",
	    gfarm_error_string(e));
	gfarm_hash_table_free(hash_nodes);

	for (i = 0; i <= GFARM_ARRAY_LENGTH(tests); i++) {
		is_large = i == GFARM_ARRAY_LENGTH(tests);
		hash_hosts = hosts_enter(hosts,
		    is_large ? large_max_rw : max_rw);
		hash_nodes = gfarm_hash_table_alloc(HOSTHASH_SIZE,
		    gfarm_hash_casefold_strptr,
		    gfarm_hash_key_equal_casefold_strptr);
		n = files_init(is_large ? large_files : tests[i].files, ents,
		    copies, array);
		(void)gfprep_greedy_nodes_assign(hash_nodes, hash_hosts, n,
		    array);
		n = is_large ? 1 : tests[i].n_conns;
		e = gfprep_connections_assign(hash_nodes, n, &conns);
		UT_CHECK(e == GFARM_ERR_NO_ERROR && conns != NULL, "%s",
		    gfarm_error_string(e));
		if (is_large) {
			UT_CHECK(conns[0].cost == 6, "%lld",
			    (long long)conns[0].cost);
			UT_CHECK(gfarm_list_length(&conns[0].nodes_base) == 30,
			    "%d", gfarm_list_length(&conns[0].nodes_base));
		} else {
			for (j = 0; j < n; j++)
				UT_CHECK(conns[j].cost == tests[i].costs[j],
				    "%s: #%d: %lld", tests[i].name, j,
				    (long long)conns[j].cost);
		}
		gfprep_connections_free(conns, n);
		gfprep_hash_host_to_nodes_free(hash_nodes);
		gfarm_hash_table_free(hash_hosts);
	}
}

int
main(void)
{
	host_order();
	file_order();
	greedy_assign();
	greedy_assign_files();
	connections_assign();
	return (ut_result());
}
