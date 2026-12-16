#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libc/ldtls.h>
#include "vita_jsextobj_internal.h"

#define WEB_PLUGIN_LIB_NID 0x3CC337B1U

typedef struct WebPluginVtable {
	void (*destroyD1)(void *self);
	void (*destroyD0)(void *self);
	int32_t (*queryInterface)(void *self, uint32_t iid, void **outInterface);
	void (*getModuleHandle)(void *self, SceUID *outModId, void **outFuncTable);
	void (*setModuleHandle)(void *self, SceUID modId, void *funcTable);
} WebPluginVtable;

typedef struct WebPluginObject {
	const WebPluginVtable *vtable;
} WebPluginObject;

typedef int (*WebPluginCreateFn)(void **outPlugin);
typedef void (*WebPluginDestroyFn)(void *plugin);

typedef struct WebPluginFuncTable {
	WebPluginCreateFn create;
	WebPluginDestroyFn destroy;
} WebPluginFuncTable;

extern SceUID sceKernelLoadStartModule(const char *path, SceSize args, void *argp,
                                       int flags, void *option, int *status);
extern int sceKernelUnloadModule(SceUID modid, int flags, void *option);
extern int sceKernelStopUnloadModule(SceUID modid, SceSize args, void *argp,
                                     int flags, void *option, int *status);
extern int SceLibKernel_BEF71602(SceUID modid, SceUInt32 libNid, unsigned int count,
                                 const SceUInt32 *nids, void **entries);
extern int SceLibKernel_70867F93(SceUID modid, SceUInt32 libNid, SceSize count,
                                 void *entries);

const LdTlsDescRegionInfo *_sceLdTlsModuleInfo = NULL;

static SceUInt32 g_webPluginNids[2] = {
	0x9F9213AFU,
	0x8F78AB7CU
};

static void *(*g_allocFunc)(size_t size) = NULL;
static void (*g_freeFunc)(void *ptr) = NULL;

int sceWebPluginInit(const SceWebPluginInitParam *param)
{
	if (g_allocFunc != NULL && g_freeFunc != NULL)
		return -4;
	if (param->allocFunc == NULL || param->freeFunc == NULL)
		return -5;
	g_allocFunc = param->allocFunc;
	g_freeFunc = param->freeFunc;
	return 0;
}

int sceWebPluginTerm(void)
{
	if (g_allocFunc == NULL && g_freeFunc == NULL)
		return -4;
	g_allocFunc = NULL;
	g_freeFunc = NULL;
	return 0;
}

SceUID sceWebLoadPlugin(const char *path, void **outPlugin)
{
	SceUID modid;
	int ret;
	WebPluginFuncTable *funcTable = NULL;
	WebPluginObject *pluginObj = NULL;

	if (g_allocFunc == NULL && g_freeFunc == NULL)
		return -4;
	if (path == NULL || outPlugin == NULL)
		return -2;

	modid = sceKernelLoadStartModule(path, 0, NULL, 0, NULL, NULL);
	if (modid < 0)
		return modid;

	funcTable = (WebPluginFuncTable *)g_allocFunc(sizeof(WebPluginFuncTable));
	if (funcTable != NULL) {
		ret = SceLibKernel_BEF71602(modid, WEB_PLUGIN_LIB_NID, 2,
		                            g_webPluginNids, (void **)funcTable);
		if (ret >= 0) {
			ret = funcTable->create((void **)&pluginObj);
			if (ret >= 0) {
				pluginObj->vtable->setModuleHandle(pluginObj, modid, funcTable);
				*outPlugin = pluginObj;
				return modid;
			}
		}
	} else {
		ret = -7;
	}

	sceKernelUnloadModule(modid, 0, NULL);
	if (funcTable != NULL)
		g_freeFunc(funcTable);
	return ret;
}

int sceWebUnloadPlugin(void *plugin)
{
	WebPluginObject *pluginObj = (WebPluginObject *)plugin;
	SceUID modid;
	WebPluginFuncTable *funcTable;

	if (g_allocFunc == NULL && g_freeFunc == NULL)
		return -4;
	if (pluginObj == NULL)
		return -2;

	pluginObj->vtable->getModuleHandle(pluginObj, &modid, (void **)&funcTable);
	funcTable->destroy(pluginObj);
	SceLibKernel_70867F93(modid, WEB_PLUGIN_LIB_NID, 2, funcTable);
	g_freeFunc(funcTable);
	return sceKernelStopUnloadModule(modid, 0, NULL, 0, NULL, NULL);
}
