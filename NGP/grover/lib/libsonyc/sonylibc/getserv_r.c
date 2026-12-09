/*
 * The reentrant service calls as the GNU C library has them: the entry is copied into
 * the caller's buffer and returned through a pointer. They are made over NetBSD's own
 * reentrant calls (_bsd_getservent_r and the others, see servent.h) on the data of the calls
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
#include "servent.h"

/* the names NetBSD's calls have in the library are used as they are here */
#undef getservent_r
#undef getservbyname_r
#undef getservbyport_r
#undef setservent_r
#undef endservent_r

extern mutex_t _servent_mutex;
extern struct servent_data _servent_data;

#define WEAK	__attribute__((__weak__))

int	getservent_r(struct servent *, char *, size_t, struct servent **) WEAK;
void	setservent_r(int) WEAK;
void	endservent_r(void) WEAK;
int	getservbyport_r(int, const char *, struct servent *, char *, size_t,
	    struct servent **) WEAK;
int	getservbyname_r(const char *, const char *, struct servent *, char *, size_t,
	    struct servent **) WEAK;

/* NetBSD's sources in the library call it by its internal name */
__strong_alias(_getservbyport_r,getservbyport_r)

static __inline int	servent_result(struct servent *, struct servent *, char *, size_t,
			    struct servent **);

void
setservent_r(int stayopen)
{

	mutex_lock(&_servent_mutex);
	_bsd_setservent_r(stayopen, &_servent_data);
	mutex_unlock(&_servent_mutex);
}

void
endservent_r(void)
{

	mutex_lock(&_servent_mutex);
	_bsd_endservent_r(&_servent_data);
	mutex_unlock(&_servent_mutex);
}

int
getservbyport_r(int port, const char *proto, struct servent *result_buf, char *buf,
    size_t buflen, struct servent **result)
{
	struct servent *s;

	mutex_lock(&_servent_mutex);
	s = _bsd_getservbyport_r(port, proto, &_servent_data.serv, &_servent_data);
	return servent_result(s, result_buf, buf, buflen, result);
}

int
getservbyname_r(const char *name, const char *proto, struct servent *result_buf, char *buf,
    size_t buflen, struct servent **result)
{
	struct servent *s;

	mutex_lock(&_servent_mutex);
	s = _bsd_getservbyname_r(name, proto, &_servent_data.serv, &_servent_data);
	return servent_result(s, result_buf, buf, buflen, result);
}

int
getservent_r(struct servent *result_buf, char *buf, size_t buflen, struct servent **result)
{
	struct servent *s;

	mutex_lock(&_servent_mutex);
	s = _bsd_getservent_r(&_servent_data.serv, &_servent_data);
	return servent_result(s, result_buf, buf, buflen, result);
}

/*
 * Give the entry a lookup found to the caller and leave the lock: 0, -1 when there is no
 * entry, or ERANGE when the buffer is too small for it. The protocol's name is the last
 * of the strings.
 */
static __inline int
servent_result(struct servent *s, struct servent *result_buf, char *buf, size_t buflen,
    struct servent **result)
{
	size_t aliases_len;
	size_t fixed_size;
	char **aliases;
	char *cp;
	int count;
	int i;

	if (s == NULL) {
		*result = NULL;
		mutex_unlock(&_servent_mutex);
		return -1;
	}

	aliases_len = 0;
	for (count = 0; s->s_aliases[count] != NULL; count++)
		aliases_len += strlen(s->s_aliases[count]) + 1;

	fixed_size = (count + 2) * sizeof(char *) + 2;
	if (strlen(s->s_name) + strlen(s->s_proto) + aliases_len + fixed_size >= buflen) {
		errno = ERANGE;
		*result = NULL;
		mutex_unlock(&_servent_mutex);
		return errno;
	}

	aliases = (char **)(void *)buf;
	aliases[count + 1] = NULL;
	result_buf->s_aliases = aliases;

	cp = buf + (count + 1) * sizeof(char *) + 1;
	strcpy(cp, s->s_name);
	result_buf->s_name = cp;
	cp += strlen(s->s_name) + 1;

	for (i = 0; s->s_aliases[i] != NULL; i++) {
		strcpy(cp, s->s_aliases[i]);
		result_buf->s_aliases[i] = cp;
		cp += strlen(s->s_aliases[i]) + 1;
	}
	result_buf->s_port = s->s_port;
	result_buf->s_aliases[i] = NULL;
	strcpy(cp, s->s_proto);
	result_buf->s_proto = cp;

	*result = result_buf;
	mutex_unlock(&_servent_mutex);
	return 0;
}
