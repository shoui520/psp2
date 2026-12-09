/*
 * gethostbyname2_r() with the GNU C library's interface, made over gethostbyname2(): the
 * lookup runs under a lock, and the entry it leaves in the resolver's own storage is copied
 * into the caller's buffer. The buffer gets the address pointer list and the alias pointer
 * list first (from the next multiple of four), then the addresses, the name and the aliases.
 *
 * The copy is made after the lock is left.
 */

#include <sys/types.h>

#include <errno.h>
#include <netdb.h>
#include <string.h>

#include "reentrant.h"

int	gethostbyname2_r(const char *, int, struct hostent *, char *, size_t,
	    struct hostent **, int *);

static mutex_t gethostbyname2_r_mutex = MUTEX_INITIALIZER;

int
gethostbyname2_r(const char *name, int af, struct hostent *ret, char *buf, size_t buflen,
    struct hostent **result, int *h_errnop)
{
	struct hostent *hp;
	char *aligned;
	char *cp;
	char **list;
	size_t len;
	int count;
	int i;

	if (h_errnop == NULL) {
		errno = ENOENT;
		return -1;
	}
	if (ret == NULL || buf == NULL || buflen == 0) {
		errno = EINVAL;
		mutex_lock(&gethostbyname2_r_mutex);
		*h_errnop = h_errno;
		mutex_unlock(&gethostbyname2_r_mutex);
		return -1;
	}

	mutex_lock(&gethostbyname2_r_mutex);
	hp = gethostbyname2(name, af);
	if (hp == NULL) {
		errno = ENOENT;
		*h_errnop = h_errno;
		mutex_unlock(&gethostbyname2_r_mutex);
		return -1;
	}
	*h_errnop = h_errno;
	mutex_unlock(&gethostbyname2_r_mutex);

	aligned = (char *)(((unsigned long)buf + 3) & ~3UL);
	len = aligned - buf;

	/* the two lists' ends, and a pointer for every address and alias */
	count = 2;
	for (i = 0; hp->h_addr_list[i] != NULL; i++) {
		len += hp->h_length;
		count++;
	}
	for (i = 0; hp->h_aliases[i] != NULL; i++) {
		len += strlen(hp->h_aliases[i]) + 1;
		count++;
	}
	len += strlen(hp->h_name) + 1;
	if (buflen < len + count * sizeof(char *)) {
		errno = ERANGE;
		return -1;
	}

	list = (char **)(void *)aligned;
	ret->h_addr_list = list;
	ret->h_addrtype = hp->h_addrtype;
	len = hp->h_length;
	ret->h_length = len;
	cp = aligned + count * sizeof(char *);
	for (i = 0; hp->h_addr_list[i] != NULL; i++) {
		memcpy(cp, hp->h_addr_list[i], len);
		ret->h_addr_list[i] = cp;
		cp += len;
		list++;
	}
	ret->h_addr_list[i] = NULL;

	len = strlen(hp->h_name) + 1;
	strcpy(cp, hp->h_name);
	ret->h_aliases = list + 1;
	ret->h_name = cp;
	cp += len;
	for (i = 0; hp->h_aliases[i] != NULL; i++) {
		len = strlen(hp->h_aliases[i]) + 1;
		strcpy(cp, hp->h_aliases[i]);
		ret->h_aliases[i] = cp;
		cp += len;
	}
	ret->h_aliases[i] = NULL;

	mutex_lock(&gethostbyname2_r_mutex);
	*h_errnop = h_errno;
	mutex_unlock(&gethostbyname2_r_mutex);

	*result = ret;
	return 0;
}
