/*
 * The reentrant protocol calls as the GNU C library has them: the entry is copied into
 * the caller's buffer and returned through a pointer. They are made over NetBSD's own
 * reentrant calls (_bsd_getprotoent_r and the others, see protoent.h) on the data of the calls
 * that are not reentrant, under those calls' lock.
 *
 * The buffer gets the list of alias pointers first, then the strings. The list is counted
 * with two pointers more than there are aliases, and the strings begin one byte after the
 * first of the two, over the second.
 */

#include <sys/types.h>

#include <errno.h>
#include <netdb.h>
#include <string.h>

#include "reentrant.h"
#include "protoent.h"

/* the names NetBSD's calls have in the library are used as they are here */
#undef getprotoent_r
#undef getprotobyname_r
#undef getprotobynumber_r
#undef setprotoent_r
#undef endprotoent_r

extern mutex_t _protoent_mutex;
extern struct protoent_data _protoent_data;

#define WEAK	__attribute__((__weak__))

int	getprotoent_r(struct protoent *, char *, size_t, struct protoent **) WEAK;
void	setprotoent_r(int) WEAK;
void	endprotoent_r(void) WEAK;
int	getprotobynumber_r(int, struct protoent *, char *, size_t, struct protoent **) WEAK;
int	getprotobyname_r(const char *, struct protoent *, char *, size_t,
	    struct protoent **) WEAK;

static __inline int	protoent_result(struct protoent *, struct protoent *, char *, size_t,
			    struct protoent **);

void
setprotoent_r(int stayopen)
{

	mutex_lock(&_protoent_mutex);
	_bsd_setprotoent_r(stayopen, &_protoent_data);
	mutex_unlock(&_protoent_mutex);
}

void
endprotoent_r(void)
{

	mutex_lock(&_protoent_mutex);
	_bsd_endprotoent_r(&_protoent_data);
	mutex_unlock(&_protoent_mutex);
}

int
getprotobynumber_r(int proto, struct protoent *result_buf, char *buf, size_t buflen,
    struct protoent **result)
{
	struct protoent *p;

	mutex_lock(&_protoent_mutex);
	p = _bsd_getprotobynumber_r(proto, &_protoent_data.proto, &_protoent_data);
	return protoent_result(p, result_buf, buf, buflen, result);
}

int
getprotobyname_r(const char *name, struct protoent *result_buf, char *buf, size_t buflen,
    struct protoent **result)
{
	struct protoent *p;

	mutex_lock(&_protoent_mutex);
	p = _bsd_getprotobyname_r(name, &_protoent_data.proto, &_protoent_data);
	return protoent_result(p, result_buf, buf, buflen, result);
}

int
getprotoent_r(struct protoent *result_buf, char *buf, size_t buflen,
    struct protoent **result)
{
	struct protoent *p;

	mutex_lock(&_protoent_mutex);
	p = _bsd_getprotoent_r(&_protoent_data.proto, &_protoent_data);
	return protoent_result(p, result_buf, buf, buflen, result);
}

/*
 * Give the entry a lookup found to the caller and leave the lock: 0, -1 when there is no
 * entry, or ERANGE when the buffer is too small for it.
 */
static __inline int
protoent_result(struct protoent *p, struct protoent *result_buf, char *buf, size_t buflen,
    struct protoent **result)
{
	size_t aliases_len;
	size_t fixed_size;
	char **aliases;
	char *cp;
	int count;
	int i;

	if (p == NULL) {
		*result = NULL;
		mutex_unlock(&_protoent_mutex);
		return -1;
	}

	aliases_len = 0;
	for (count = 0; p->p_aliases[count] != NULL; count++)
		aliases_len += strlen(p->p_aliases[count]) + 1;

	fixed_size = (count + 2) * sizeof(char *) + 1;
	if (strlen(p->p_name) + aliases_len + fixed_size >= buflen) {
		errno = ERANGE;
		*result = NULL;
		mutex_unlock(&_protoent_mutex);
		return errno;
	}

	aliases = (char **)(void *)buf;
	aliases[count + 1] = NULL;
	result_buf->p_aliases = aliases;

	cp = buf + (count + 1) * sizeof(char *) + 1;
	strcpy(cp, p->p_name);
	result_buf->p_name = cp;
	cp += strlen(p->p_name) + 1;

	for (i = 0; p->p_aliases[i] != NULL; i++) {
		strcpy(cp, p->p_aliases[i]);
		result_buf->p_aliases[i] = cp;
		cp += strlen(p->p_aliases[i]) + 1;
	}
	result_buf->p_proto = p->p_proto;
	result_buf->p_aliases[i] = NULL;

	*result = result_buf;
	mutex_unlock(&_protoent_mutex);
	return 0;
}
