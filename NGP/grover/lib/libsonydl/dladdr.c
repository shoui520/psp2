/*
 * dladdr(): the object and the symbol an address belongs to.
 */

#include "libsonydl.h"

int
dladdr(const void *address, Dl_info *info)
{
	int found;

	mutex_lock(&__dl_mutex);
	found = __dladdr(address, info);
	_dlerror_record(rtld_dlerror());
	mutex_unlock(&__dl_mutex);

	return found;
}
