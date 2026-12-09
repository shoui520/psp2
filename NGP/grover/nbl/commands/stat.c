/*
 * stat.c - stat: show a file's status
 */
#include <sys/types.h>
#include <sys/stat.h>

#include "stand.h"
#include "cmd.h"

const char *stat_examples[] = {
	NULL
};

int
shell_stat(int argc, char **argv)
{
	struct stat st;
	char *path;
	int fd, ret;

	if (argc != 2)
		return (-1);
	path = argv[1];
	fd = oopen(path, 0);
	if (fd < 0)
		return (-1);
	ret = fstat(fd, &st);
	oclose(fd);
	if (ret == 0) {
		printf("File \"%s\"\n", path);
		printf("Size: %llx, Blocks %llx, Blocksize 0x%x\n", st.st_size, st.st_blocks,
		    st.st_blksize);
		printf("Access: 0%o, Uid: %d, Gid: %d, Links: %d\n", st.st_mode, st.st_uid,
		    st.st_gid, st.st_nlink);
	}
	return (ret);
}
