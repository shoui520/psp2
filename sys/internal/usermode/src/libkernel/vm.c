#include <scetypes.h>

struct ThreadSizedRecord;

extern int sceKernelSuspendThreadForVM(SceUID id);
extern int sceKernelResumeThreadForVM(SceUID id);
extern int sceKernelSetThreadContextForVM(SceUID id,
		const struct ThreadSizedRecord *cpu,
		const struct ThreadSizedRecord *vfp);
extern int sceKernelGetThreadContextForVM(SceUID id,
		struct ThreadSizedRecord *cpu, struct ThreadSizedRecord *vfp);
extern int sceKernelWaitException(SceUID id, struct ThreadSizedRecord *info,
		SceUInt *timeout);
extern int sceKernelWaitExceptionCB(SceUID id, struct ThreadSizedRecord *info,
		SceUInt *timeout);

int SceKernelForVM_sceKernelSuspendThreadForVM(SceUID id)
{
	int result = sceKernelSuspendThreadForVM(id);

	return result & (result >> 31);
}

int SceKernelForVM_sceKernelResumeThreadForVM(SceUID id)
{
	int result = sceKernelResumeThreadForVM(id);

	return result & (result >> 31);
}

int SceKernelForVM_sceKernelGetThreadContextForVM(SceUID id, struct ThreadSizedRecord *cpu,
		struct ThreadSizedRecord *vfp)
{
	return sceKernelGetThreadContextForVM(id, cpu, vfp);
}

int sceKernelSuspendThreadForMono(SceUID id)
{
	return sceKernelSuspendThreadForVM(id);
}

int sceKernelResumeThreadForMono(SceUID id)
{
	return sceKernelResumeThreadForVM(id);
}

int sceKernelSetThreadContextForMono(SceUID id,
		const struct ThreadSizedRecord *cpu,
		const struct ThreadSizedRecord *vfp)
{
	return sceKernelSetThreadContextForVM(id, cpu, vfp);
}

int sceKernelGetThreadContextForMono(SceUID id, struct ThreadSizedRecord *cpu,
		struct ThreadSizedRecord *vfp)
{
	return sceKernelGetThreadContextForVM(id, cpu, vfp);
}

int sceKernelWaitExceptionForMono(SceUID id, struct ThreadSizedRecord *info,
		SceUInt *timeout)
{
	return sceKernelWaitException(id, info, timeout);
}

int sceKernelWaitExceptionCBForMono(SceUID id, struct ThreadSizedRecord *info,
		SceUInt *timeout)
{
	return sceKernelWaitExceptionCB(id, info, timeout);
}
