/*
 * getspnam(): the shadow password file's entry for a user name, read from /etc/shadow
 * into the library's own storage. NULL when there is none.
 */

#include "namespace.h"

#include <sys/types.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "reentrant.h"
#include "local.h"

#include "sys/pwd_file.h"
#include "sys/shadow.h"

struct spwd *
getspnam(const char *name)
{
	static char sp_pwdp[PW_PASSWD_SIZE];
	static char sp_namp[PW_NAME_SIZE];
	static struct spwd spwd;
	char line[SP_LINE_SIZE];
	char *last = NULL;
	FILE *fp;
	char *field;
	size_t len;

	memset(sp_namp, 0, sizeof(sp_namp));
	memset(sp_pwdp, 0, sizeof(sp_pwdp));

	if (name == NULL)
		return NULL;
	fp = fopen(SHADOW, "r");
	if (fp == NULL)
		return NULL;

	FLOCKFILE(fp);

	/* the line whose first field is the name */
	for (;;) {
		if (fgets(line, sizeof(line), fp) == NULL) {
			FUNLOCKFILE(fp);
			fclose(fp);
			return NULL;
		}
		field = line + strspn(line, " \t");
		if (*field == '\0' || *field == '#')
			continue;
		field = strtok_r(field, ":", &last);
		if (field == NULL)
			continue;
		len = strlen(name);
		if (len < strlen(field))
			len = strlen(field);
		if (strncmp(name, field, len) == 0)
			break;
	}

	FUNLOCKFILE(fp);
	fclose(fp);

	strncpy(sp_namp, field, len);
	spwd.sp_namp = sp_namp;

	field = strtok_r(NULL, ":", &last);
	if (field == NULL)
		sp_pwdp[0] = '\0';
	else
		strcpy(sp_pwdp, field);
	spwd.sp_pwdp = sp_pwdp;

	spwd.sp_lstchg = strtol(strtok_r(NULL, ":", &last), NULL, 10);
	spwd.sp_min = strtol(strtok_r(NULL, ":", &last), NULL, 10);
	spwd.sp_max = strtol(strtok_r(NULL, ":", &last), NULL, 10);
	spwd.sp_warn = strtol(strtok_r(NULL, ":", &last), NULL, 10);
	spwd.sp_inact = strtol(strtok_r(NULL, ":", &last), NULL, 10);
	spwd.sp_expire = strtol(strtok_r(NULL, ":", &last), NULL, 10);
	spwd.sp_flag = strtol(strtok_r(NULL, "\n", &last), NULL, 10);

	return &spwd;
}
