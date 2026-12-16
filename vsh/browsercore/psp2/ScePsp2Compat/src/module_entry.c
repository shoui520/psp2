#include <kernel.h>

extern int ScePsp2Compat_0A76A379(void);

const void *_sceLdTlsModuleInfo = 0;

int module_start(SceSize args, const void *argp)
{
	(void)args;
	(void)argp;
	ScePsp2Compat_0A76A379();
	return SCE_KERNEL_START_SUCCESS;
}

int module_stop(SceSize args, const void *argp)
{
	(void)args;
	(void)argp;
	return SCE_KERNEL_STOP_SUCCESS;
}
