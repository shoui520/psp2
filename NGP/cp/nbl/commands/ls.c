/*
 * ls.c - ls: list a directory (-l: with the mode, owner, size or device, time and link)
 */
#include <sys/param.h>
#include <sys/stat.h>
#include <dev/clock_subr.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"

const char *ls_examples[] = {
	"ls",
	"ls ata(0,0,1):sdm:/",
	"ls -l ram:sdm:/",
	"ls null:proc:/",
	NULL
};

int
shell_ls(int argc, char **argv)
{
	const char *perms[8] = {
		"---", "--x", "-w-", "-wx", "r--", "r-x", "rw-", "rwx"
	};
	struct clock_ymdhms dt;
	struct stat st;
	char name[256], link[256], path[256];
	char *dir;
	int lflag, dirfd, fd, n;

	dir = argv[1];
	if (argc < 2 || argc > 3) {
		printf("usage: ls [-l] path\n");
		return (-1);
	}
	if (argc == 3 && strcmp(dir, "-l") == 0) {
		lflag = 1;
		dir = argv[2];
	} else
		lflag = 0;
	dirfd = opendir(dir);
	if (dirfd < 0) {
#line 59
		NBL_ERR("opendir() failed: %d : errno = %d\n", dirfd, errno);
		return (-1);
	}
	while (readdir(dirfd, name, &st) == 0) {
		if (lflag == 1) {
			printf("%c%s%s%s %s ", " pc d b - l s"[(st.st_mode & S_IFMT) >> 12],
			    perms[(st.st_mode & S_IRWXU) >> 6],
			    perms[(st.st_mode & S_IRWXG) >> 3],
			    perms[st.st_mode & S_IRWXO], st.st_uid != 0 ? "user" : "root");
			if (!S_ISBLK(st.st_mode) && !S_ISCHR(st.st_mode))
				printf("%8lld ", st.st_size);
			else
				printf("%3d,%3d, ", major(st.st_dev), minor(st.st_dev));
			clock_secs_to_ymdhms(st.st_mtime, &dt);
			printf("%04d/%02d/%02d %02d:%02d:%02d ", dt.dt_year, dt.dt_mon,
			    dt.dt_day, dt.dt_hour, dt.dt_min, dt.dt_sec);
			if (!S_ISLNK(st.st_mode))
				printf("%32s", name);
			else {
				/* the link's target, read from the link */
				link[0] = '\0';
				strcpy(path, dir);
				if (dir[strlen(dir) - 1] != '/')
					strcat(path, "/");
				strcat(path, name);
				fd = open(path, F_READ | F_NOINFLATE);
				if (fd >= 0) {
					n = read(fd, link, sizeof(link) - 1);
					link[n] = '\0';
					close(fd);
				}
				printf("%s -> %s", name, link);
			}
			printf("\n");
		} else
			printf("%s\n", name);
	}
	closedir(dirfd);
	return (0);
}
