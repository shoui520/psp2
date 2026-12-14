#pragma once

#include <scetypes.h>

#ifdef __cplusplus
extern "C" {
#endif

int sceSysmoduleLoadModuleInternalWithArgUser(SceUInt32 id, SceSize args, void *argp,
					      SceUInt32 flags, int *status);
int sceSysmoduleUnloadModuleInternalWithArgUser(SceUInt32 id, SceSize args, void *argp,
						SceUInt32 flags, int *status);

#ifdef __cplusplus
}
#endif
