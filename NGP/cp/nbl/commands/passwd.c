/*
 * passwd.c - passwd: set NBL's password (-e: clear it)
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"
#include "passwd.h"

/* read a password after prompt, and put its hash in hash */
static int
passwd(char *hash, const char *prompt)
{
	int ret;

	ret = passwd_input(hash, prompt);
	switch (ret) {
	case PASSWD_EABORT:
#line 41
		NBL_ERR("Aborted\n");
		break;
	case PASSWD_ESHORT:
#line 44
		NBL_ERR("%s is too short\n", passwd_name());
		break;
	}
	return (ret);
}

/* read the new password twice, and put its hash in hash */
static int
get_passwd(char *hash)
{
	char prompt[32];
	char retyped[PASSWD_HASHLEN];
	int ret;

	snprintf(prompt, sizeof(prompt), "New %s: ", passwd_name());
	ret = passwd(hash, prompt);
	if (ret < 0)
		return (ret);
	snprintf(prompt, sizeof(prompt), "Retype new %s: ", passwd_name());
	ret = passwd(retyped, prompt);
	if (ret < 0)
		return (ret);
	if (strcmp(hash, retyped) != 0) {
#line 68
		NBL_ERR("do not match\n");
		return (-1);
	}
	return (0);
}

int
shell_passwd(int argc, char **argv)
{
	char hash[PASSWD_HASHLEN];
	int ret;

	if (argc > 1) {
		if (strcmp(argv[1], "-e") == 0)
			return (passwd_clear());
		return (-1);
	}
	ret = get_passwd(hash);
	if (ret < 0)
		return (ret);
	ret = passwd_set(hash);
	if (ret == 0)
		printf("%s is successfully updated\n", passwd_name());
	return (ret);
}
