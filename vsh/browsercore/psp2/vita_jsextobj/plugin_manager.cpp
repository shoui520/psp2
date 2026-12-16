#include <stdio.h>
#include <string.h>
#include <scetypes.h>
#include "vita_jsextobj_internal.h"

extern "C" int sceAppMgrConvertVs0UserDrivePath(const char *path, char *mountPoint,
                                                int bufSize);

namespace SceWebCore {

namespace {

struct WebPluginEntry {
	SceUID modid;
	const char *path;
	void *plugin;
};

WebPluginEntry g_plugins[] = {
	{ 0, "vs0:/data/external/webcore/jx_web_filtering.suprx", NULL },
	{ 0, NULL, NULL }
};

bool g_pluginsLoaded = false;

} /* namespace */

int32_t LoadWebPlugins(void)
{
	if (g_pluginsLoaded)
		return 0;

	for (WebPluginEntry *entry = g_plugins; entry->path != NULL; ++entry) {
		char mountPoint[256] = { 0 };
		IWebPlugin *plugin = NULL;
		IJSExtObjectPlugin *extPlugin = NULL;

		if (sceAppMgrConvertVs0UserDrivePath(entry->path, mountPoint,
		                                     sizeof(mountPoint)) == 0) {
			SceUID modid = sceWebLoadPlugin(mountPoint, reinterpret_cast<void **>(&plugin));
			if (modid < 0) {
				printf("sceWebLoadPlugin() failed, err=0x%08x\n", modid);
			} else {
				int32_t err = plugin->QueryInterface(
					CE_IID_JS_EXT_PLUGIN, reinterpret_cast<void **>(&extPlugin));
				if (err != 0) {
					printf("QueryInterface() failed, err=0x%08x\n", err);
				} else {
					extPlugin->Initialize();
					VitaJSExtObjectFactory *factory = extPlugin->GetFactory();
					if (factory != NULL)
						RegisterFactory(factory);
					extPlugin->Finalize();
					extPlugin = NULL;
					entry->plugin = plugin;
					entry->modid = modid;
					if (modid > 0)
						entry->modid = modid;
				}
			}
		}
	}

	GetFactoryList().FinalizeRegistration();
	g_pluginsLoaded = true;
	return 0;
}

void UnloadWebPlugins(void)
{
	for (WebPluginEntry *entry = g_plugins; entry->path != NULL; ++entry)
		sceWebUnloadPlugin(entry->plugin);
}

} /* namespace SceWebCore */
