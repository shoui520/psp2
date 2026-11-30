/*
 * getpwnam(): the password file's entry for a user name, read from /etc/passwd into the
 * library's own storage. NULL when there is none, or with ERANGE when a field is longer
 * than its storage.
 */

#include <sys/types.h>

#include <errno.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sys/pwd_file.h"

struct passwd *getpwnam(const char *) __attribute__((__weak__));
/* NetBSD's sources in the library call it by its internal name */
__strong_alias(_getpwnam,getpwnam)

struct passwd *
getpwnam(const char *name)
{
	static char pw_shell[PW_PATH_SIZE];
	static char pw_dir[PW_PATH_SIZE];
	static char pw_gecos[PW_GECOS_SIZE];
	static char pw_passwd[PW_PASSWD_SIZE];
	static char pw_name[PW_NAME_SIZE];
	static struct passwd pwd;
	char line[PW_LINE_SIZE];
	char number[PW_NUMBER_SIZE];
	FILE *fp;
	char *field;
	char *end;
	size_t size;
	int name_len;
	int len;

	memset(pw_name, 0, sizeof(pw_name));
	memset(pw_passwd, 0, sizeof(pw_passwd));
	memset(pw_gecos, 0, sizeof(pw_gecos));
	memset(pw_dir, 0, PW_PATH_CLEARED);
	memset(pw_shell, 0, PW_PATH_CLEARED);

	if (name == NULL)
		return NULL;
	fp = fopen(_PATH_PASSWD, "r");
	if (fp == NULL)
		return NULL;

	/* the line whose first field is the name */
	for (;;) {
		if (fgets(line, sizeof(line), fp) == NULL)
			return NULL;
		if (line[0] == '#')
			continue;
		end = strchr(line, ':');
		if (end == NULL)
			continue;
		len = end - line;
		name_len = strlen(name);
		if (strncmp(name, line, (name_len >= len) ? name_len : len) == 0)
			break;
	}
	fclose(fp);

	size = len + 1;
	if (size > sizeof(pw_name)) {
		errno = ERANGE;
		return NULL;
	}
	strlcpy(pw_name, line, size);
	pwd.pw_name = pw_name;

	field = end + 1;
	end = strchr(field, ':');
	size = end - field + 1;
	if (size > sizeof(pw_passwd)) {
		errno = ERANGE;
		return NULL;
	}
	strlcpy(pw_passwd, field, size);
	pwd.pw_passwd = pw_passwd;

	field = end + 1;
	end = strchr(field, ':');
	size = end - field + 1;
	if (size > sizeof(number)) {
		errno = ERANGE;
		return NULL;
	}
	strlcpy(number, field, size);
	pwd.pw_uid = atoi(number);

	field = end + 1;
	end = strchr(field, ':');
	size = end - field + 1;
	if (size > sizeof(number)) {
		errno = ERANGE;
		return NULL;
	}
	strlcpy(number, field, size);
	pwd.pw_gid = atoi(number);

	field = end + 1;
	end = strchr(field, ':');
	size = end - field + 1;
	if (size > sizeof(pw_gecos)) {
		errno = ERANGE;
		return NULL;
	}
	strlcpy(pw_gecos, field, size);
	pwd.pw_gecos = pw_gecos;

	field = end + 1;
	end = strchr(field, ':');
	size = end - field + 1;
	if (size > sizeof(pw_dir)) {
		errno = ERANGE;
		return NULL;
	}
	strlcpy(pw_dir, field, size);
	pwd.pw_dir = pw_dir;

	field = end + 1;
	end = strchr(field, '\n');
	size = end - field + 1;
	if (size > sizeof(pw_shell)) {
		errno = ERANGE;
		return NULL;
	}
	strlcpy(pw_shell, field, size);
	pwd.pw_shell = pw_shell;

	return &pwd;
}
