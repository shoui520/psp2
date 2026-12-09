/*
 * sdmlog_cmds.c - sdmlog: the SDM log's commands (add, sync, clear, show)
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"
#include "sdmlog.h"

static int	sdmlog_cmd_sync __P((int, char **));
static int	sdmlog_cmd_add __P((int, char **));
static int	sdmlog_cmd_show __P((int, char **));
static int	sdmlog_cmd_clear __P((int, char **));

static struct cmd sdmlog_cmdtab[] = {
	{ "add", sdmlog_cmd_add, "add [-a] <logmsg>", NULL, NULL },
	{ "sync", sdmlog_cmd_sync, "sync", NULL, NULL },
	{ "clear", sdmlog_cmd_clear, "clear", NULL, NULL },
	{ "show", sdmlog_cmd_show, "show", NULL, NULL },
	{ NULL, NULL, NULL, NULL, NULL }
};

/* the message of an SDM log error */
static __inline const char *
sdmlog_strerror(int error)
{
	switch (error) {
	case SDMLOG_ERR_NOTOPEN:
		return ("No device for SDMlog");
	case SDMLOG_ERR_IO:
		return ("I/O error");
	case SDMLOG_ERR_INVAL:
		return ("Invalid argument");
	case SDMLOG_ERR_TRUNCATED:
		return ("No space for log");
	default:
		return ("Unknown error");
	}
}

static int
sdmlog_cmd_sync(int argc, char **argv)
{
	int ret;

	ret = sdmlog_sync();
	if (ret < 0)
		printf("# sdmlog_sync error: %s\n", sdmlog_strerror(ret));
	return (ret);
}

/* add each message; -a gathers the ones after it, to be written when a chunk is full */
static int
sdmlog_cmd_add(int argc, char **argv)
{
	int ret, i, async;

	ret = 0;
	async = 0;
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-a") == 0) {
			async = 1;
			continue;
		}
		if (async)
			ret = sdmlog_add_async(argv[i]);
		else
			ret = sdmlog_add(argv[i]);
		if (ret < 0)
			printf("# %s error: %s\n", async ? "sdmlog_add_async" : "sdmlog_add",
			    sdmlog_strerror(ret));
	}
	return (ret);
}

int
shell_sdmlog(int argc, char **argv)
{
	struct cmd *c;
	int ret;

	if (argc < 2) {
		printf("usage: sdmlog <command> [arg...]\n");
		for (c = sdmlog_cmdtab; c->c_name != NULL; c++)
			printf("    sdmlog %s\n", c->c_usage);
		return (SDMLOG_ERR_IO);
	}
	ret = sdmlog_open();
	if (ret < 0) {
		printf("# sdmlog_open error: %s\n", sdmlog_strerror(ret));
		return (ret);
	}
	for (c = sdmlog_cmdtab; c->c_name != NULL; c++) {
		if (strcmp(argv[1], c->c_name) == 0)
			return ((*c->c_handler)(argc - 1, argv + 1));
	}
	printf("# unknown command: %s\n", argv[1]);
	return (SDMLOG_ERR_NOTOPEN);
}

static int
sdmlog_cmd_show(int argc, char **argv)
{
	int ret;

	ret = sdmlog_show();
	if (ret < 0)
		printf("# sdmlog_show error: %s\n", sdmlog_strerror(ret));
	return (ret);
}

static int
sdmlog_cmd_clear(int argc, char **argv)
{
	int ret;

	ret = sdmlog_clear();
	if (ret < 0)
		printf("# sdmlog_clear error: %s\n", sdmlog_strerror(ret));
	return (ret);
}
