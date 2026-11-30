/*
 * dlclose(): an object loaded by dlopen() given back to the dynamic linker.
 */

#include "libsonydl.h"

int
dlclose(void *handle)
{
	int error;

	mutex_lock(&__dl_mutex);
	error = __dlclose(handle);
	_dlerror_record(rtld_dlerror());
	mutex_unlock(&__dl_mutex);

	return error;
}
