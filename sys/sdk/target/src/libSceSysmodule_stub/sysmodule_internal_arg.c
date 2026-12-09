/*
 * SceSysmodule internal-with-arg user-mode stub wrappers (libSceSysmodule_stub).
 * Sony's SDK builds these wrappers with GCC 4.8 without stack protector,
 * packing flags and status into SysmoduleUserOpt before invoking the syscall.
 */
#include <scetypes.h>
#include <sysmodule/sysmodule.h>
#include "sysmodule_internal_arg.h"

int sceSysmoduleLoadModuleInternalWithArgUser(SceUInt32 id, SceSize args, void *argp,
					      SceUInt32 flags, int *status)
{
	SysmoduleUserOpt opt;

	opt.flags = flags;
	opt.status = status;
	return sceSysmoduleLoadModuleInternalWithArg(id, args, argp, &opt);
}

int sceSysmoduleUnloadModuleInternalWithArgUser(SceUInt32 id, SceSize args, void *argp,
						SceUInt32 flags, int *status)
{
	SysmoduleUserOpt opt;

	opt.flags = flags;
	opt.status = status;
	return sceSysmoduleUnloadModuleInternalWithArg(id, args, argp, &opt);
}
