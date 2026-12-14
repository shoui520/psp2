/*
 * mkfs.c - mkfs: make a file system (uvfat: with the options of UVFAT_Format())
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"
#include "../uvfat/uvfat.h"

const char *mkfs_examples[] = {
	"mkfs ata(0,0,1):sdm:/",
	NULL
};

static void
mkfs_usage(void)
{
	printf("usage: mkfs [ -v ] [ -n ] [ -b BLOCKSIZE ] \\\n"
	    "            [ -t FAT12 | FAT16 | UVFAT12 | UVFAT16 ] \\\n"
	    "            [ -c FATNUM ]\n");
}

int
shell_mkfs(int argc, char **argv)
{
	UVFAT_FORMAT_OPT opt;
	char devname[32];
	char fsname[32];
	char *path, *file;
	int i, ret;

	if (argc < 2)
		return (-1);
	path = argv[argc - 1];
	fileparse(path, devname, fsname, &file);
	if (strcmp(fsname, "uvfat") == 0) {
		memset(&opt, 0, sizeof(opt));
		for (i = 1; i < argc - 1; i++) {
			if (strcmp(argv[i], "-v") == 0)
				opt.Verbose = 1;
			else if (strcmp(argv[i], "-n") == 0)
				opt.NoWrite = 1;
			else if (strcmp(argv[i], "-t") == 0 && i + 1 < argc - 1) {
				if (strcmp(argv[i + 1], "FAT12") == 0)
					opt.FatType = UVFAT_FORMAT_FAT12;
				else if (strcmp(argv[i + 1], "FAT16") == 0)
					opt.FatType = UVFAT_FORMAT_FAT16;
				else if (strcmp(argv[i + 1], "UVFAT12") == 0)
					opt.FatType = UVFAT_FORMAT_UVFAT12;
				else if (strcmp(argv[i + 1], "UVFAT16") == 0)
					opt.FatType = UVFAT_FORMAT_UVFAT16;
				else {
					mkfs_usage();
					errno = EINVAL;
					return (-1);
				}
				i++;
			} else if (strcmp(argv[i], "-b") == 0 && i + 1 < argc - 1)
				opt.BlockSize = strtoul(argv[++i], NULL, 0);
			else if (strcmp(argv[i], "-c") == 0 && i + 1 < argc - 1)
				opt.FatNum = strtoul(argv[++i], NULL, 0);
		}
		ret = mkfs(path, &opt);
		if (ret == -1 && errno == EINVAL)
			mkfs_usage();
	} else
		ret = mkfs(path, NULL);
	return (ret);
}
