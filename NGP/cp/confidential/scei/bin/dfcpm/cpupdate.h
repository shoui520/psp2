/*
 * The CP's own software, asked about and updated with the cpupdate.sh script.
 */

#ifndef CPUPDATE_H
#define CPUPDATE_H

#define CPUPDATE_PROGRAM	"/confidential/scei/bin/cpupdate.sh"
#define CPUPDATE_LINE_SIZE	256
#define CPUPDATE_COMMAND_SIZE	1024

/* the banks the software is kept in */
#define CPUPDATE_BANK_NORMAL0	0
#define CPUPDATE_BANK_NORMAL1	1
#define CPUPDATE_BANK_RECOVERY	2

/* how the last update went: where it failed, or where it is */
#define CPUPDATE_OK			0
#define CPUPDATE_FAIL(step)		(int)(0x80000000 | ((step) << 8))
#define CPUPDATE_UPDATING(step)		(0x10000 | ((step) << 8))
#define CPUPDATE_PREPARATION		1
#define CPUPDATE_EXTRACT		2
#define CPUPDATE_PRE_SCRIPT		3
#define CPUPDATE_VERSION_CHECK		4
#define CPUPDATE_NBL			5
#define CPUPDATE_KERNEL			6
#define CPUPDATE_USERLAND		7
#define CPUPDATE_POST_SCRIPT		8
#define CPUPDATE_COMPLETION		9

#define CPUPDATE_BOARD_ID_TWO	0xff	/* the host's side and the target's differ */

int cpupdate_parse_hex_byte(const char *text);
int cpupdate_parse_version(const char *text);
int cpupdate_parse_status(const char *text);
int cpupdate_parse_bank(const char *text);
int cpupdate_exec(char *arguments, char *output, int size, int *length);
int cpupdate_switch_active_bank(int bank);
int cpupdate_update(const char *image, const char *key, const char *work, int bank,
    bool ignore_version, bool background);
int cpupdate_get_hex_byte(char *command);
int cpupdate_get_last_update_status(int *status);
int cpupdate_get_versions(int *version, int *board_id, int *firmware_version,
    int *recovery_firmware_version, bool target);
int cpupdate_get_banks(int *boot_bank, int *active_bank);

#endif /* CPUPDATE_H */
