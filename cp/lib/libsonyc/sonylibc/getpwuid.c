/*
 * getpwuid(): the password file's entry for a user's number, read from /etc/passwd into the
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

struct passwd *getpwuid(uid_t) __attribute__((__weak__));
/* NetBSD's sources in the library call it by its internal name */
__strong_alias(_getpwuid,getpwuid)

struct passwd *
getpwuid(uid_t uid)
{
	static char pw_shell[PW_PATH_SIZE];
	static char pw_dir[PW_PATH_SIZE];
	static char pw_gecos[PW_GECOS_SIZE];
	static char pw_passwd[PW_PASSWD_SIZE];
	static char pw_name[PW_NAME_SIZE];
	static struct passwd pwd;
	char line[PW_LINE_SIZE];
	char uid_text[PW_UID_TEXT_SIZE];
	char number[PW_UID_TEXT_SIZE];
	FILE *fp;
	char *field;
	char *end;
	size_t size;
	char *name_end;
	int fields;

	memset(pw_name, 0, sizeof(pw_name));
	memset(pw_passwd, 0, sizeof(pw_passwd));
	memset(pw_gecos, 0, sizeof(pw_gecos));
	memset(pw_dir, 0, PW_PATH_CLEARED);
	memset(pw_shell, 0, PW_PATH_CLEARED);

	sprintf(uid_text, "%u", uid);
	fp = fopen(_PATH_PASSWD, "r");
	if (fp == NULL)
		return NULL;

	/* the line whose third field begins with the number */
	for (;;) {
		if (fgets(line, sizeof(line), fp) == NULL)
			return NULL;
		if (line[0] == '#')
			continue;
		name_end = strchr(line, ':');
		if (name_end == NULL)
			continue;
		end = name_end;
		fields = 0;
		do {
			field = end + 1;
			end = strchr(field, ':');
			fields++;
		} while (end != NULL && fields != 2);
		if (end == NULL)
			continue;
		if (strncmp(uid_text, field, strlen(uid_text)) == 0)
			break;
	}
	fclose(fp);

	size = name_end - line + 1;
	if (size > sizeof(pw_name)) {
		errno = ERANGE;
		return NULL;
	}
	strlcpy(pw_name, line, size);
	pwd.pw_name = pw_name;
	end = name_end;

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
