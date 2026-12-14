/*
 * nbl_exec.c - the program on the SD card, which the target may run before it boots
 *
 * The program is the first regular file named exec* in the card's folder for the board,
 * run only where the folder's key file is the target's (verify_key_file()).
 */
#include <sys/param.h>
#include <sys/stat.h>
#include <lib/libkern/libkern.h>
#include <lib/libsa/loadfile.h>

#include "stand.h"
#include "cmd.h"
#include "nbl.h"

/* the SD card's program: the first regular file named exec* there */
#define SD_PROGRAM_DIR		"mmca1:uvfat:/sdsony/grover/bin/"
#define SD_PROGRAM_NAME		"exec"
#define SD_PROGRAM_PATH_LEN	128

/*
 * run the SD card's program, where its folder's key is the target's: a script by nsh,
 * any other file loaded and run; 1 when it ran, 0 when there is none
 */
int
exec_sd_program(void)
{
	char name[SD_PROGRAM_PATH_LEN];
	char path[SD_PROGRAM_PATH_LEN];
	struct stat st;
	char *argv[1];
	char *end;
	int fd, ret;

	if ((fd = opendir(SD_PROGRAM_DIR)) < 0)
		return (0);
	while ((ret = readdir(fd, name, &st)) == 0) {
		if (S_ISREG(st.st_mode) &&
		    strncmp(SD_PROGRAM_NAME, name, sizeof(SD_PROGRAM_NAME) - 1) == 0)
			break;
	}
	closedir(fd);
	if (ret != 0)
		return (0);
	if (verify_key_file(SD_PROGRAM_DIR) < 0)
		return (0);
	console_enable();
	end = name + strlen(name);
	if (strcmp(".sh", end - 3) == 0 || strcmp(".nsh", end - 4) == 0) {
		strcpy(path, SD_PROGRAM_DIR);
		strcat(path, name);
		nsh(path, 0);
		return (1);
	}
	strcpy(path, SD_PROGRAM_DIR);
	strcat(path, name);
	if (load(path, 0, marks) < 0)
		return (0);
	argv[0] = path;
	exec_nup(1, argv);
	return (1);
}
