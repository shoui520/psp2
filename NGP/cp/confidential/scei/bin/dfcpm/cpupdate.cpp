/*
 * The CP's own software, asked about and updated.
 */

#include <sys/types.h>
#include <sys/wait.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "cpupdate.h"
#include "os.h"

struct update_status {
	const char *name;
	int status;
};

static const struct update_status update_statuses[] = {
	{ "success:OK", CPUPDATE_OK },
	{ "fail:preparation", CPUPDATE_FAIL(CPUPDATE_PREPARATION) },
	{ "fail:extract", CPUPDATE_FAIL(CPUPDATE_EXTRACT) },
	{ "fail:pre_script", CPUPDATE_FAIL(CPUPDATE_PRE_SCRIPT) },
	{ "fail:version_check", CPUPDATE_FAIL(CPUPDATE_VERSION_CHECK) },
	{ "fail:NBL", CPUPDATE_FAIL(CPUPDATE_NBL) },
	{ "fail:kernel", CPUPDATE_FAIL(CPUPDATE_KERNEL) },
	{ "fail:userland", CPUPDATE_FAIL(CPUPDATE_USERLAND) },
	{ "fail:post_script", CPUPDATE_FAIL(CPUPDATE_POST_SCRIPT) },
	{ "fail:completion", CPUPDATE_FAIL(CPUPDATE_COMPLETION) },
	{ "updating:preparation", CPUPDATE_UPDATING(CPUPDATE_PREPARATION) },
	{ "updating:extract", CPUPDATE_UPDATING(CPUPDATE_EXTRACT) },
	{ "updating:pre_script", CPUPDATE_UPDATING(CPUPDATE_PRE_SCRIPT) },
	{ "updating:version_check", CPUPDATE_UPDATING(CPUPDATE_VERSION_CHECK) },
	{ "updating:NBL", CPUPDATE_UPDATING(CPUPDATE_NBL) },
	{ "updating:kernel", CPUPDATE_UPDATING(CPUPDATE_KERNEL) },
	{ "updating:userland", CPUPDATE_UPDATING(CPUPDATE_USERLAND) },
	{ "updating:post_script", CPUPDATE_UPDATING(CPUPDATE_POST_SCRIPT) },
	{ "updating:completion", CPUPDATE_UPDATING(CPUPDATE_COMPLETION) },
	{ NULL, 0 }
};

static int recovery_firmware_version;
static int firmware_version;
static int board_id_target;
static int board_id_host;
static int version;
static bool versions_read;

static inline int
hex_digit(u_int8_t character)
{
	if ((u_int8_t)(character - '0') <= 9)
		return character - '0';
	if ((unsigned int)character - 'a' <= 5)
		return character - 'a' + 10;
	return -1;
}

/* "0x" and one or two digits */
static inline int
parse_hex_byte(const char *text)
{
	size_t length = strlen(text);
	int value;

	if (length - 3 <= 1 && text[0] == '0' && text[1] == 'x') {
		int low;

		value = hex_digit(text[2]);
		if (value == -1)
			return -1;
		if (length == 3)
			return value;
		low = hex_digit(text[3]);
		if (low != -1)
			return low | (value << 4);
	}
	return -1;
}

/* a number of the four a version has: what follows it, NULL for a bad one */
static inline const char *
parse_version_part(const char *text, const char *end, u_int8_t *part)
{
	unsigned int value = 0;

	if (text > end)
		return NULL;
	do {
		int digit = hex_digit(*text);

		value = digit | (value << 4);
		if (digit == -1)
			return NULL;
		text++;
	} while (*text != '.' && *text != '\0');
	if (value > 0xff)
		return NULL;
	*part = value;
	return text + 1;
}

/* four hexadecimal numbers with points between them, the first the highest byte */
static inline int
parse_version(const char *text)
{
	const char *end = text + strlen(text);
	int value = 0;
	int i;

	for (i = 0; i != 4; i++) {
		u_int8_t part;

		text = parse_version_part(text, end, &part);
		if (text == NULL)
			return -1;
		value = part | (value << 8);
	}
	return value;
}

static inline int
parse_status(const char *text)
{
	size_t length = strlen(text);
	int i;

	for (i = 0; update_statuses[i].name != NULL; i++) {
		if (length == strlen(update_statuses[i].name)
		    && strncmp(text, update_statuses[i].name, length) == 0)
			return update_statuses[i].status;
	}
	return -1;
}

static inline int
parse_bank(const char *text)
{
	size_t length = strlen(text);

	if (length == 7) {
		if (strncmp(text, "normal0", length) == 0)
			return CPUPDATE_BANK_NORMAL0;
		if (strncmp(text, "normal1", length) == 0)
			return CPUPDATE_BANK_NORMAL1;
	} else if (length == 8) {
		if (strncmp(text, "recovery", 8) == 0)
			return CPUPDATE_BANK_RECOVERY;
	}
	return -1;
}

int
cpupdate_parse_hex_byte(const char *text)
{
	return parse_hex_byte(text);
}

int
cpupdate_parse_version(const char *text)
{
	return parse_version(text);
}

int
cpupdate_parse_status(const char *text)
{
	return parse_status(text);
}

int
cpupdate_parse_bank(const char *text)
{
	return parse_bank(text);
}

/* the script run to its end, what it prints kept without its last new line */
int
cpupdate_exec(char *arguments, char *output, int size, int *length)
{
	int status;
	int argc;
	char **argv;
	int fds[2];
	pid_t pid;
	ssize_t count;

	pipe(fds);
	pid = fork();
	if (pid == 0) {
		os_split_arguments(&argc, &argv, arguments, CPUPDATE_PROGRAM);
		close(fds[0]);
		dup2(fds[1], STDOUT_FILENO);
		close(fds[1]);
		if (execvp(argv[0], argv) < 0)
			exit(1);
	} else {
		close(fds[1]);
	}
	if (output != NULL && length != NULL) {
		count = 0;
		*length = 0;
		do {
			*length += count;
			count = read(fds[0], output + count, size - count);
		} while (count > 0);
		output[*length] = '\0';
		if (*length > 0 && output[*length - 1] == '\n')
			output[*length - 1] = '\0';
	}
	waitpid(pid, &status, 0);
	close(fds[0]);
	return status;
}

static inline void
bank_option(char *option, int bank)
{
	const char *name;

	if (bank == CPUPDATE_BANK_NORMAL0)
		name = "normal0";
	else if (bank == CPUPDATE_BANK_NORMAL1)
		name = "normal1";
	else
		return;
	snprintf(option, 32, "-b %s", name);
}

int
cpupdate_switch_active_bank(int bank)
{
	char line[CPUPDATE_COMMAND_SIZE];
	char option[33] = " ";

	bank_option(option, bank);
	snprintf(line, sizeof(line), "%s %s", "switch-active-bank", option);
	if (cpupdate_exec(line, NULL, 0, NULL) < 0)
		return -1;
	return 0;
}

int
cpupdate_update(const char *image, const char *key, const char *work, int bank,
    bool ignore_version, bool background)
{
	char line[CPUPDATE_COMMAND_SIZE];
	char option[33] = " ";
	const char *ignore_option;
	const char *background_option;

	bank_option(option, bank);
	ignore_option = " ";
	background_option = "--background";
	if (!background)
		background_option = " ";
	if (ignore_version)
		ignore_option = "--ignore-version";
	snprintf(line, sizeof(line), "%s -k %s -i %s -w %s %s %s %s", "update", key, image,
	    work, option, ignore_option, background_option);
	if (cpupdate_exec(line, NULL, 0, NULL) < 0)
		return -1;
	return 0;
}

int
cpupdate_get_hex_byte(char *command)
{
	int length;
	char line[CPUPDATE_LINE_SIZE];

	if (cpupdate_exec(command, line, sizeof(line), &length) >= 0)
		return parse_hex_byte(line);
	return -1;
}

int
cpupdate_get_last_update_status(int *status)
{
	int length;
	char line[CPUPDATE_LINE_SIZE];
	int last;

	if (cpupdate_exec("get-last-update-status", line, sizeof(line), &length) < 0)
		return -1;
	last = parse_status(line);
	if (last == -1)
		return -1;
	*status = last;
	return 0;
}

/*
 * The versions of the CP's software and the board's number, asked once: the version of
 * the whole, the board (on a board that has two numbers, the host's side or the
 * target's), the firmware in the bank that runs and the firmware in the recovery bank.
 */
int
cpupdate_get_versions(int *version_out, int *board_id, int *firmware_version_out,
    int *recovery_firmware_version_out, bool target)
{
	if (!versions_read) {
		int length;
		char line[CPUPDATE_LINE_SIZE];
		char command[CPUPDATE_LINE_SIZE];
		int number;

		if (cpupdate_exec("get-version", line, sizeof(line), &length) < 0)
			return -1;
		number = parse_version(line);
		if (number == -1)
			return -1;
		version = number;
		number = cpupdate_get_hex_byte("get-board-id");
		if (number == -1) {
			board_id_host = -1;
			board_id_target = -1;
			return -1;
		}
		board_id_host = number;
		board_id_target = number;
		if (number == CPUPDATE_BOARD_ID_TWO) {
			board_id_host = cpupdate_get_hex_byte("get-board-id-host");
			board_id_target = cpupdate_get_hex_byte("get-board-id-target");
		}
		if (board_id_host == -1)
			return -1;
		if (cpupdate_exec("get-cp-firmware-version", line, sizeof(line), &length) < 0)
			return -1;
		firmware_version = parse_version(line);
		if (firmware_version == -1)
			return -1;
		snprintf(command, sizeof(command), "%s -b %s", "get-cp-firmware-version",
		    "recovery");
		if (cpupdate_exec(command, line, sizeof(line), &length) < 0)
			return -1;
		recovery_firmware_version = parse_version(line);
		if (recovery_firmware_version == -1)
			return -1;
		versions_read = true;
	}
	if (version_out != NULL)
		*version_out = version;
	if (board_id != NULL)
		*board_id = target ? board_id_target : board_id_host;
	if (firmware_version_out != NULL)
		*firmware_version_out = firmware_version;
	if (recovery_firmware_version_out != NULL)
		*recovery_firmware_version_out = recovery_firmware_version;
	return 0;
}

/* the bank the CP started from and the bank it starts from next */
int
cpupdate_get_banks(int *boot_bank, int *active_bank)
{
	int length;
	char line[CPUPDATE_LINE_SIZE];
	int bank;

	if (cpupdate_exec("get-boot-bank", line, sizeof(line), &length) < 0)
		return -1;
	bank = parse_bank(line);
	if (bank == -1)
		return -1;
	*boot_bank = bank;
	if (cpupdate_exec("get-active-bank", line, sizeof(line), &length) < 0)
		return -1;
	bank = parse_bank(line);
	if (bank == -1)
		return -1;
	*active_bank = bank;
	return 0;
}
