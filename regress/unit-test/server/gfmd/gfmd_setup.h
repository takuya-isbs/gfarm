/*
 * set up gfmd modules on memory, without any configuration file or database
 */

#include <stdlib.h>

/* metadb_server_host is mandatory, but it's never connected */
static char gfmd_setup_config[] = "metadb_server_host localhost\n";

static gfarm_error_t
gfmd_setup_context(void)
{
	gfarm_error_t e;
	FILE *config;
	int lineno;

	if ((e = gfarm_context_init()) != GFARM_ERR_NO_ERROR)
		return (e);
	gflog_initialize();
	config = fmemopen(gfmd_setup_config, sizeof(gfmd_setup_config) - 1,
	    "r");
	if (config == NULL)
		return (GFARM_ERR_NO_MEMORY);
	/* this closes config */
	e = gfarm_config_read_file(config, &lineno, "gfmd_setup_config");
	if (e != GFARM_ERR_NO_ERROR)
		return (e);
	gfarm_config_set_default_ports();
	gfarm_config_set_default_misc();
	return (GFARM_ERR_NO_ERROR);
}
