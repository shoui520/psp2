/*
 * dlsym(): a symbol's address; the dynamic linker searches from the caller's object for
 * the special handles.
 */

#include "libsonydl.h"

void *
dlsym(void *handle, const char *name)
{
	void *caller = __builtin_return_address(0);
	void *address;

	mutex_lock(&__dl_mutex);
	address = __dlsym(handle, name, caller);
	_dlerror_record(rtld_dlerror());
	mutex_unlock(&__dl_mutex);

	return address;
}
