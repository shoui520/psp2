#include <sys/param.h>
#include <sys/socket.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/in_systm.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "net.h"

/*
 * NBL's environment: named values kept by a store (the SDM registry), read by getenv(),
 * written by setenv() and listed by printenv().
 */

/* a variable's attributes */
#define	ENV_RDONLY	0x0001	/* kept by clearenv, not deleted or set by setenv */
#define	ENV_HIDDEN	0x0002	/* not listed by printenv */

/* a store of variables */
struct envsw {
	int	(*es_open) __P((void));
	int	(*es_close) __P((void));
	int	(*es_set) __P((const char *name, const char *value, int len, int attr));
	int	(*es_get) __P((const char *name, char *buf, int len, int attr));
	int	(*es_protect) __P((const char *name));
	int	(*es_unprotect) __P((const char *name));
	int	(*es_clear) __P((void));
	int	(*es_print) __P((const char *name));
	int	(*es_sync) __P((void));
};

/* the variables with attributes of their own */
struct envattr {
	char	*ea_name;
	int	ea_attr;
};

/* the SDM registry's calls; they return an error negated */
#define	SDR_ENOTOPEN	1001	/* the registry is not open */
#define	SDR_EINVAL	1002
#define	SDR_ENOSPC	1003
#define	SDR_ENOENT	1004
#define	SDR_ENOMEM	1005
#define	SDR_EIO		1006
#define	SDR_EACCES	1007	/* the entry is protected */

int	sdr_open __P((void));
int	sdr_close __P((void));
int	sdr_sync __P((void));
int	sdr_print __P((void));
int	sdr_length __P((const char *));
int	sdr_get __P((const char *, char *, int));
int	sdr_clear __P((void));
int	sdr_delete __P((const char *));
int	sdr_add __P((const char *, const char *, int));
int	sdr_add_locked __P((const char *, const char *, int, int));
int	sdr_hide __P((const char *));
int	sdr_protect __P((const char *));
int	sdr_unprotect __P((const char *));

char	*passwd_name __P((void));
char	*passwd_salt_name __P((void));

static int sdrenv_open __P((void));
static int sdrenv_close __P((void));
static int sdrenv_set __P((const char *, const char *, int, int));
static int sdrenv_get __P((const char *, char *, int, int));
static int sdrenv_protect __P((const char *));
static int sdrenv_unprotect __P((const char *));
static int sdrenv_clear __P((void));
static int sdrenv_print __P((const char *));
static int sdrenv_sync __P((void));

static struct envattr envattrs[] = {
	{ "__rsvd0000__", 0 },
	{ "__rsvd0001__", 0 },
	{ "", 0 },
};

static struct envsw envsw[] = {
	{ sdrenv_open, sdrenv_close, sdrenv_set, sdrenv_get, sdrenv_protect, sdrenv_unprotect,
	  sdrenv_clear, sdrenv_print, sdrenv_sync },
	{ NULL },
};

static int envattrinit = 1;

static struct envsw *curenv;	/* the store open */
static int envopen;
static char passwdname[12];
static char passwdsaltname[32];

/*
 * Open the first store that opens.
 */
static void
env_init(void)
{
	struct envsw *es;

	if (envopen)
		return;
	for (es = envsw; es->es_open != NULL; es++) {
		if ((*es->es_open)() == 0) {
			curenv = es;
			envopen = 1;
			return;
		}
	}
}

/*
 * Delete every variable not read-only.
 */
int
clearenv(void)
{
	int error;

	env_init();
	if (curenv == NULL) {
		errno = ENXIO;
		return (-1);
	}
	if (curenv->es_clear == NULL) {
		errno = EACCES;
		return (-1);
	}
	error = (*curenv->es_clear)();
	if (error >= 0 && curenv->es_sync != NULL)
		error = (*curenv->es_sync)();
	return (error);
}

/*
 * Print `name' and its value, or (name NULL) every variable not hidden.
 */
int
printenv(name)
	const char *name;
{
	env_init();
	if (curenv == NULL) {
		errno = ENXIO;
		return (-1);
	}
	if (curenv->es_print == NULL)
		return (0);
	return ((*curenv->es_print)(name));
}

/*
 * Close the store, before the loaded program runs.
 */
int
env_close(void)
{
	int error;

	if (curenv == NULL) {
		errno = ENXIO;
		return (-1);
	}
	if (curenv->es_close == NULL)
		return (0);
	error = (*curenv->es_close)();
	curenv = NULL;
	envopen = 0;
	return (error);
}

/*
 * The attributes of `name'. The password's variables are named at run time.
 */
static int
env_attr(name)
	const char *name;
{
	struct envattr *ea;

	if (envattrinit) {
		for (ea = envattrs; ea->ea_name[0] != '\0'; ea++) {
			if (strcmp(ea->ea_name, "__rsvd0000__") == 0) {
				strcpy(passwdname, passwd_name());
				ea->ea_name = passwdname;
			} else if (strcmp(ea->ea_name, "__rsvd0001__") == 0) {
				strcpy(passwdsaltname, passwd_salt_name());
				ea->ea_name = passwdsaltname;
			} else
				continue;
			ea->ea_attr = ENV_HIDDEN;
		}
		envattrinit = 0;
	}

	for (ea = envattrs; ea->ea_name[0] != '\0'; ea++)
		if (strcmp(ea->ea_name, name) == 0)
			return (ea->ea_attr);
	return (0);
}

/*
 * The value of `name' in `buf' (at most `len' bytes), from the store open or else the
 * first other store that has it: its length, or -1 and errno.
 */
int
getenv(name, buf, len)
	const char *name;
	char *buf;
	int len;
{
	struct envsw *es;
	int attr, error;

	env_init();
	if (name == NULL || buf == NULL) {
		errno = EINVAL;
		return (-1);
	}
	if (curenv == NULL) {
		errno = ENXIO;
		return (-1);
	}

	attr = env_attr(name);
	error = 0;
	for (es = curenv; es->es_open != NULL; es++) {
		if (es->es_get == NULL)
			continue;
		if (es != curenv) {
			error = (*es->es_open)();
			if (error == 0)
				error = (*es->es_get)(name, buf, len, attr);
			if (es->es_close != NULL)
				(*es->es_close)();
		} else
			error = (*es->es_get)(name, buf, len, attr);
		if (error >= 0)
			break;
	}
	return (error);
}

/*
 * An address from the variable `name', when there is one.
 */
static void
getenv_inaddr(name, addr)
	const char *name;
	n_long *addr;
{
	char buf[16];

	if (getenv(name, buf, sizeof(buf)) >= 0)
		*addr = inet_addr(buf);
}

/*
 * The network's addresses from the environment ("myip", "servip", "gateip", "netmask").
 */
void
env_getnetparams(void)
{
	myip[0].s_addr = 0;
	servip[0].s_addr = 0;
	gateip[0].s_addr = 0;
	netmask[0] = htonl(0xffffff00);
	rootip.s_addr = 0;

	getenv_inaddr("myip", &myip[0].s_addr);
	getenv_inaddr("servip", &servip[0].s_addr);
	getenv_inaddr("gateip", &gateip[0].s_addr);
	getenv_inaddr("netmask", &netmask[0]);
}

/*
 * Set (or with value NULL delete) a variable that stays read-only.
 */
int
setenv_readonly(name, value, len)
	const char *name, *value;
	int len;
{
	int error, protecterror, syncerror;

	env_init();
	if (name == NULL) {
		errno = EINVAL;
		return (-1);
	}
	if (curenv == NULL) {
		errno = ENXIO;
		return (-1);
	}
	if (curenv->es_set == NULL) {
		errno = EACCES;
		return (-1);
	}
	if (curenv->es_unprotect != NULL) {
		error = (*curenv->es_unprotect)(name);
		if (error < 0 && errno != ENOENT)
			return (error);
	}

	error = (*curenv->es_set)(name, value, len, env_attr(name));
	if (value != NULL && curenv->es_protect != NULL)
		protecterror = (*curenv->es_protect)(name);
	else
		protecterror = 0;
	syncerror = 0;
	if (curenv->es_sync != NULL)
		syncerror = (*curenv->es_sync)();
	if (error < 0 || protecterror < 0 || syncerror < 0)
		return (-1);
	return (0);
}

/*
 * Set `name' to the `len' bytes of `value', or (value NULL) delete it.
 */
int
setenv(name, value, len)
	const char *name, *value;
	int len;
{
	int error;

	env_init();
	if (name == NULL) {
		errno = EINVAL;
		return (-1);
	}
	if (curenv == NULL) {
		errno = ENXIO;
		return (-1);
	}
	if (curenv->es_set == NULL) {
		errno = EACCES;
		return (-1);
	}
	error = (*curenv->es_set)(name, value, len, env_attr(name));
	if (error >= 0 && curenv->es_sync != NULL)
		error = (*curenv->es_sync)();
	return (error);
}

/*
 * The store on the SDM registry.
 */

/*
 * The errno for an error of the registry.
 */
static __inline int
sdr_errno(error)
	int error;
{
	switch (-error) {
	case SDR_ENOTOPEN:
		return (ENXIO);
	case SDR_ENOSPC:
		return (ENOSPC);
	case SDR_ENOENT:
		return (ENOENT);
	case SDR_ENOMEM:
		return (ENOMEM);
	case SDR_EIO:
		return (EIO);
	case SDR_EACCES:
		return (EACCES);
	case SDR_EINVAL:
	default:
		return (EINVAL);
	}
}

static int
sdrenv_close(void)
{
	int error;

	if ((error = sdr_close()) < 0) {
		errno = sdr_errno(error);
		return (-1);
	}
	return (0);
}

static int
sdrenv_open(void)
{
	int error;

	if ((error = sdr_open()) < 0) {
		errno = sdr_errno(error);
		return (-1);
	}
	return (0);
}

static int
sdrenv_sync(void)
{
	int error;

	if ((error = sdr_sync()) < 0) {
		errno = sdr_errno(error);
		return (-1);
	}
	return (0);
}

static int
sdrenv_print(name)
	const char *name;
{
	char *value;
	int len, error;

	if (name == NULL) {
		if ((error = sdr_print()) < 0) {
			errno = sdr_errno(error);
			return (-1);
		}
		return (0);
	}

	if ((len = sdr_length(name)) < 0)
		return (0);
	if ((value = alloc(len + 1)) == NULL) {
		errno = EINVAL;
		return (-1);
	}
	if ((error = sdr_get(name, value, len)) < 0) {
		free(value, len);
		errno = sdr_errno(error);
		return (-1);
	}
	value[len] = '\0';
	printf("%s=%s\n", name, value);
	free(value, len + 1);
	return (0);
}

static int
sdrenv_clear(void)
{
	int error;

	if ((error = sdr_clear()) < 0) {
		errno = sdr_errno(error);
		return (-1);
	}
	return (0);
}

static int
sdrenv_unprotect(name)
	const char *name;
{
	int error;

	if ((error = sdr_unprotect(name)) < 0) {
		errno = sdr_errno(error);
		return (-1);
	}
	return (0);
}

static int
sdrenv_protect(name)
	const char *name;
{
	int error;

	if ((error = sdr_protect(name)) < 0) {
		errno = sdr_errno(error);
		return (-1);
	}
	return (0);
}

static int
sdrenv_get(name, buf, len, attr)
	const char *name;
	char *buf;
	int len, attr;
{
	int error;

	if ((error = sdr_get(name, buf, len)) < 0) {
		errno = sdr_errno(error);
		return (-1);
	}
	return (error);
}

static int
sdrenv_set(name, value, len, attr)
	const char *name, *value;
	int len, attr;
{
	int error;

	if (value == NULL) {
		if (attr & ENV_RDONLY) {
			errno = EACCES;
			return (-1);
		}
		error = sdr_delete(name);
	} else if (attr & ENV_RDONLY)
		error = sdr_add_locked(name, value, len, attr & ENV_HIDDEN);
	else {
		error = sdr_add(name, value, len);
		if (error >= 0 && (attr & ENV_HIDDEN) != 0) {
			if ((error = sdr_hide(name)) < 0) {
				sdr_delete(name);
				errno = sdr_errno(error);
				return (-1);
			}
		}
	}
	if (error < 0) {
		errno = sdr_errno(error);
		return (-1);
	}
	return (0);
}
