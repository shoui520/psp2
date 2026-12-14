/*
 * dlopen(): an object loaded by the dynamic linker.
 */

#include "libsonydl.h"

void *
dlopen(const char *path, int mode)
{
	void *handle;

	mutex_lock(&__dl_mutex);
	handle = __dlopen(path, mode);
	_dlerror_record(rtld_dlerror());
	mutex_unlock(&__dl_mutex);

	return handle;
}
