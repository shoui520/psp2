#include <scetypes.h>

int _ExitInProgress = 0;

int main(void)
{
	return 0;
}

int module_start(SceSize args, const void *argp)
{
	(void)args;
	(void)argp;
	return 0;
}

int module_stop(SceSize args, const void *argp)
{
	(void)args;
	(void)argp;
	return 0;
}

void module_exit(SceSize args, const void *argp)
{
	(void)args;
	(void)argp;
}
