/*
 * SceDbRecoveryPlugin: the module's entry points.
 */
#include <stddef.h>
#include <scetypes.h>
#include <module/module.h>
#include "../../../shell/src/livespace_db/lsdb_keys.h"
#include "dbrecovery_plugin.h"

using namespace paf;

static Plugin::ModuleInterface s_moduleInterface = {
	dbRecoveryPluginSetParam,
	dbRecoveryPluginInit,
	dbRecoveryPluginStart,
	dbRecoveryPluginStop,
	dbRecoveryPluginExit
};

extern "C" int module_start(SceSize argSize, const void *argBlock)
{
	dbRecoveryRunInitArray();
	(*static_cast<Module *const *>(argBlock))->SetInterface(1, &s_moduleInterface);
	return 0;
}

extern "C" int module_stop(SceSize argSize, const void *argBlock)
{
	dbRecoveryRunFiniArray();
	return 0;
}
