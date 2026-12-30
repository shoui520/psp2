/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): user-side SceVshBridge call wrapper.
 */
#include <kernel/syscall_copy.h>

extern "C" int _vshAppMgrRegisterPath(const char *path, void *a, const SyscallUnusedArgs *uargs);

int RegisterAppMgrPath(const char *path, void *arg)
{
	SyscallUnusedArgs unused;

	return _vshAppMgrRegisterPath(path, arg, &unused);
}
