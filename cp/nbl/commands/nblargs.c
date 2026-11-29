/*
 * nblargs.c - nblargs: add (-a), delete (-d) or list (-l) NBLArgs entries
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"
#include "nblargs.h"

/* what the options ask for */
#define	NBLARGS_CMD_NONE	0
#define	NBLARGS_CMD_ADD		1
#define	NBLARGS_CMD_DEL		2
#define	NBLARGS_CMD_LIST	3
#define	NBLARGS_CMD_USAGE	4

#define	NBLARGS_USAGE \
	"Usage:\n" \
	"  nblargs -a \"<key>\" [ -p \"<params...>\" ] -b <addr> -s <size> \n" \
	"                                           Add NBLArgs key\n" \
	"  nblargs -d \"<key>\"                     Delete NBLArgs\n" \
	"  nblargs -l                               List added NBLArgs\n" \
	"  nblargs                                  Show usage\n"

static int
nblargs_add_cmd(char *key, char *param, int addr, int size)
{
	struct nblargs_entry *na;
	u_int32_t keylen;
	int i, ret;

	if (addr == -1 || size == -1) {
		printf(NBLARGS_USAGE);
		return (-1);
	}
	na = NULL;
	keylen = strlen(key);
	if (keylen == 0) {
#line 54
		NBL_ERR("Null Key length.\n");
		return (-1);
	}
	for (i = 0; i < NBLARGS_NUM_TABLE; i++) {
		ret = nblargs_get(i, &na);
		if (ret < 0) {
#line 64
			NBL_ERR("nblargs_get() returned error.\n");
			return (-1);
		}
		if (ret == 0)
			break;
		if (na->keylen != 0 &&
		    strncmp(key, na->key, na->keylen < keylen ? keylen : na->keylen) == 0) {
#line 72
			NBL_ERR("Key=\"%s\" is already registered.\n", key);
			return (-1);
		}
	}
	return (nblargs_add(key, addr, size, param));
}

static int
nblargs_del_cmd(char *key)
{
	struct nblargs_entry *na;
	u_int32_t keylen;
	int i, ret;

	na = NULL;
	keylen = strlen(key);
	if (keylen == 0) {
#line 106
		NBL_ERR("Null Key length.\n");
		return (-1);
	}
	for (i = 0; i < NBLARGS_NUM_TABLE; i++) {
		ret = nblargs_get(i, &na);
		if (ret < 0) {
#line 113
			NBL_ERR("nblargs_get() returned error.\n");
			return (-1);
		}
		if (ret == 0) {
#line 117
			NBL_ERR("Key=\"%s\" not found\n", key);
			return (-1);
		}
		if (na->keylen != 0 &&
		    strncmp(key, na->key, na->keylen < keylen ? keylen : na->keylen) == 0) {
			memset(na, 0, sizeof(*na));
			nblargs_set(i, na);
			printf("Key=\"%s\" deleted.\n", key);
			return (0);
		}
	}
	return (ret);
}

static int
nblargs_list_cmd(void)
{
	struct nblargs_entry *na;
	int i, n, ret;

	na = NULL;
	n = 0;
	for (i = 0; i < NBLARGS_NUM_TABLE; i++) {
		ret = nblargs_get(i, &na);
		if (ret < 0) {
#line 153
			NBL_ERR("nblargs_get() returned error.\n");
			return (-1);
		}
		if (ret == 0)
			break;
		if (na->keylen != 0) {
			printf(" [%d]: key=\"%s\", addr=0x%08x, size=0x%x, param=\"%s\"\n", n,
			    na->key, na->addr, na->size, na->paramlen != 0 ? na->param : "");
			n++;
		}
	}
	printf("%d NBLArgs entry found.\n", n);
	return (0);
}

int
shell_nblargs(int argc, char **argv)
{
	char key[NBLARGS_KEY_LEN];
	char param[NBLARGS_PARAM_LEN];
	char *keyarg, *paramarg;
	int i, len, cmd, addr, size, ret;

	memset(key, 0, sizeof(key));
	memset(param, 0, sizeof(param));
	cmd = NBLARGS_CMD_NONE;
	keyarg = NULL;
	paramarg = NULL;
	addr = -1;
	size = -1;
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-a") == 0) {
			if (++i >= argc) {
				printf(NBLARGS_USAGE);
				return (-1);
			}
			keyarg = argv[i];
			if (cmd != NBLARGS_CMD_NONE) {
				printf(NBLARGS_USAGE);
				return (-1);
			}
			cmd = NBLARGS_CMD_ADD;
		}
		if (strcmp(argv[i], "-p") == 0) {
			if (++i >= argc) {
				printf(NBLARGS_USAGE);
				return (-1);
			}
			paramarg = argv[i];
		}
		if (strcmp(argv[i], "-b") == 0) {
			if (++i >= argc) {
				printf(NBLARGS_USAGE);
				return (-1);
			}
			addr = atoi(argv[i]);
		}
		if (strcmp(argv[i], "-s") == 0) {
			if (++i >= argc) {
				printf(NBLARGS_USAGE);
				return (-1);
			}
			size = atoi(argv[i]);
		}
		if (strcmp(argv[i], "-d") == 0) {
			if (++i >= argc) {
				printf(NBLARGS_USAGE);
				return (-1);
			}
			keyarg = argv[i];
			if (cmd != NBLARGS_CMD_NONE) {
				printf(NBLARGS_USAGE);
				return (-1);
			}
			cmd = NBLARGS_CMD_DEL;
		}
		if (strcmp(argv[i], "-l") == 0) {
			if (cmd != NBLARGS_CMD_NONE) {
				printf(NBLARGS_USAGE);
				return (-1);
			}
			i++;
			cmd = NBLARGS_CMD_LIST;
		}
	}
	if (keyarg != NULL) {
		len = strlen(keyarg);
		strncpy(key, keyarg, len < NBLARGS_KEY_LEN ? len : NBLARGS_KEY_LEN);
	}
	if (paramarg != NULL) {
		len = strlen(paramarg);
		strncpy(param, paramarg, len < NBLARGS_PARAM_LEN ? len : NBLARGS_PARAM_LEN);
	}
	switch (cmd) {
	case NBLARGS_CMD_ADD:
		ret = nblargs_add_cmd(key, param, addr, size);
		break;
	case NBLARGS_CMD_DEL:
		ret = nblargs_del_cmd(key);
		break;
	case NBLARGS_CMD_LIST:
		ret = nblargs_list_cmd();
		break;
	case NBLARGS_CMD_NONE:
	case NBLARGS_CMD_USAGE:
		printf(NBLARGS_USAGE);
		ret = -1;
		break;
	default:
		ret = 0;
		break;
	}
	return (ret);
}
