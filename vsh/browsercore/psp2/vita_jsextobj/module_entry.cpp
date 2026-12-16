#include <stdlib.h>
#include <scetypes.h>
#include "vita_jsextobj_internal.h"

namespace {

typedef void (*ModuleStartRegisterFn)(const SceWebCore::CEEntryPointDesc *desc, void *userData);

struct ModuleStartArgs {
	ModuleStartRegisterFn registerCallback;
	void *userData;
};

const SceWebCore::CEEntryPointDesc kEntryPointDesc = {
	"CEJSPrivilegeExtObjectGetEntryPoint",
	&SceWebCore::CEJSPrivilegeExtObjectGetEntryPoint
};

} /* namespace */

extern "C" int module_start(SceSize arglen, const void *argp)
{
	SceWebPluginInitParam initParam;
	initParam.size = sizeof(initParam);
	initParam.allocFunc = &malloc;
	initParam.freeFunc = &free;

	int ret = sceWebPluginInit(&initParam);
	if (ret != 0)
		return ret;

	ret = SceWebCore::LoadWebPlugins();
	if (ret != 0)
		return ret;

	if (arglen == sizeof(ModuleStartArgs) && argp != NULL) {
		const ModuleStartArgs *startArgs = static_cast<const ModuleStartArgs *>(argp);
		startArgs->registerCallback(&kEntryPointDesc, startArgs->userData);
	}
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	SceWebCore::UnloadWebPlugins();
	sceWebPluginTerm();
	return 0;
}
