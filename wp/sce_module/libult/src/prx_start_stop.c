#include "wp_ult.h"

int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	if (wpUltInitializeRuntimeModule() != 0) {
		sceClibPrintf("%sAssertion Failed:\t%s\n", "prx_start_stop.c:33:", "ret == SCE_OK");
		sceKernelExitProcess(0);
	}
	return 0;
}

int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	if (wpUltFinalizeRuntimeModule() != 0) {
		sceClibPrintf("%sAssertion Failed:\t%s\n", "prx_start_stop.c:51:", "ret == SCE_OK");
		sceKernelExitProcess(0);
	}
	return 0;
}

int module_exit(void)
{
	wpUltFinalizeRuntimeModule();
	return 0;
}
