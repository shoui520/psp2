/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): entry point, allocator replacement, and PAF loop.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/sysmem.h>
#include <std/new>
#include <std/string.h>
#include <std/string>
#include <common/main_thread_call_list.h>
#include <appmgr.h>
#include <framework.h>
#include <plugin.h>
#include "panorama_plugin.h"

using namespace paf;

extern "C" {
int sceAppMgrDestroyAppByAppId(int appId);
int sceAppMgrGetAppParam(char *param);

extern const char sceProcessName[] = "ScePanorama";
extern const char sceUserMainThreadName[] = "ScePanoramaMain";
extern const int sceUserMainThreadPriority = 0x100000F3;
extern const unsigned int sceUserMainThreadStackSize = 0x40000;
extern const unsigned int sceLibcHeapSize = 0x40000;
}

#define PANORAMA_RESOURCE		"vs0:app/NPXS10095/panorama_plugin.rco"
#define PANORAMA_CALLER			"__main__"
#define PANORAMA_FRAMEWORK_POOL_SIZE	0x100000
#define PANORAMA_PLUGIN_HEAP_SIZE	0x400000
#define APP_PARAM_SIZE			0x400
#define APP_EVENT_QUIT_REQUEST		0x20000001
#define APP_EVENT_RELAUNCH		0x20000004
#define APP_EVENT_SYSTEM		0x20000010
#define APP_ID_SELF			(-2)
#define PANORAMA_NOTIFY_EXIT		1

#define USER_MALLOC_LARGE_THRESHOLD	0x800000u
#define USER_MALLOC_PAGE_ALIGN		0x1000u

struct PanoramaAllocHeader {
	SceUID uid;
	void *base;
	size_t size;
	size_t reserved;
};

static string s_appParam;

static inline void ReadAppParam()
{
	char param[APP_PARAM_SIZE];

	param[0] = '\0';
	sce_paf_memset(param + 1, 0, APP_PARAM_SIZE - 1);
	if (sceAppMgrGetAppParam(param) == 0) {
		param[APP_PARAM_SIZE - 1] = '\0';
		if (param[0] != '\0')
			s_appParam = param;
	}
}

static inline PanoramaInterface *GetPanoramaInterface()
{
	Plugin *plugin = Plugin::Find(PANORAMA_PLUGIN_NAME);

	if (plugin == NULL)
		return NULL;
	return (PanoramaInterface *)plugin->GetInterface(PANORAMA_PLUGIN_INTERFACE);
}

static void *PanoramaAlloc(size_t size)
{
	PanoramaAllocHeader header;

	if (size >= USER_MALLOC_LARGE_THRESHOLD) {
		SceSize aligned = (SceSize)((size + sizeof(PanoramaAllocHeader) +
					     (USER_MALLOC_PAGE_ALIGN - 1)) &
					    ~(USER_MALLOC_PAGE_ALIGN - 1));
		SceUID uid = sceKernelAllocMemBlock("user malloc",
						    SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,
						    aligned, NULL);
		if (uid < 0)
			return NULL;
		header.uid = uid;
		header.size = size;
		if (sceKernelGetMemBlockBase(uid, &header.base) < 0) {
			sceKernelFreeMemBlock(uid);
			return NULL;
		}
		*(PanoramaAllocHeader *)header.base = header;
		SceKernelFreeMemorySizeInfo info;

		info.size = sizeof(info);
		if (sceKernelGetFreeMemorySize(&info) == 0) {
			sce_paf_printf_dummy();
			sce_paf_printf_dummy();
			sce_paf_printf_dummy();
		}
		return (uint8_t *)header.base + sizeof(PanoramaAllocHeader);
	}

	void *ptr = sce_paf_malloc(size + sizeof(PanoramaAllocHeader));

	if (ptr == NULL)
		return NULL;
	header.uid = -1;
	header.base = ptr;
	header.size = size;
	*(PanoramaAllocHeader *)ptr = header;
	return (uint8_t *)ptr + sizeof(PanoramaAllocHeader);
}

extern "C" {
void user_malloc_init(void)
{
}

void user_malloc_finalize(void)
{
}

void *user_malloc(size_t size)
{
	return PanoramaAlloc(size);
}

void user_free(void *ptr)
{
	if (ptr == NULL)
		return;
	PanoramaAllocHeader *header = (PanoramaAllocHeader *)ptr - 1;

	if (header->uid >= 0)
		sceKernelFreeMemBlock(header->uid);
	else
		sce_paf_free(header->base);
}

void *user_calloc(size_t nelem, size_t size)
{
	size_t total = nelem * size;
	void *ptr = PanoramaAlloc(total);

	sce_paf_memset(ptr, 0, total);
	return ptr;
}

void *user_realloc(void *ptr, size_t size)
{
	PanoramaAllocHeader *header = (PanoramaAllocHeader *)ptr - 1;
	size_t oldSize = header->size;
	void *newPtr = PanoramaAlloc(size);
	size_t copySize = (size < oldSize) ? size : oldSize;

	sce_paf_memcpy(newPtr, ptr, copySize);
	return newPtr;
}

void *user_memalign(size_t boundary, size_t size)
{
	size_t aligned = (boundary + size - 1) & ~(boundary - 1);

	return PanoramaAlloc(aligned);
}

void *user_reallocalign(void *ptr, size_t size, size_t boundary)
{
	(void)ptr;
	(void)size;
	(void)boundary;
	return NULL;
}

int user_malloc_stats(void *mmsize)
{
	(void)mmsize;
	return 0;
}

int user_malloc_stats_fast(void *mmsize)
{
	(void)mmsize;
	return 0;
}

size_t user_malloc_usable_size(void *ptr)
{
	PanoramaAllocHeader *header = (PanoramaAllocHeader *)ptr - 1;

	return header->size;
}
}

static void OnCommonResourceLoaded(void)
{
}

static void OnFrame(void *userdata)
{
	(void)userdata;
	int count = 0;

	sceAppMgrReceiveEventNum(&count);
	for (int i = 0; i < count; ++i) {
		SceAppMgrAppEvent event;

		sceAppMgrReceiveEvent(&event);
		switch ((int)event.eventId) {
		case SCE_APPMGR_SYSTEMEVENT_ON_RESUME:
			if (!Framework::Instance()->IsShutdownRequested()) {
				PanoramaInterface *iface = GetPanoramaInterface();

				if (iface != NULL)
					iface->resume();
			}
			break;
		case APP_EVENT_QUIT_REQUEST:
			Framework::Instance()->RequestShutdown();
			break;
		case APP_EVENT_RELAUNCH: {
			PanoramaInterface *iface = GetPanoramaInterface();

			if (iface != NULL) {
				ReadAppParam();
				iface->relaunch(s_appParam.c_str());
				s_appParam = "";
			}
			break;
		}
		case APP_EVENT_SYSTEM: {
			PanoramaInterface *iface = GetPanoramaInterface();

			if (iface != NULL)
				iface->onSystemEvent();
			break;
		}
		default:
			break;
		}
	}
}

static void OnPluginLoaded(Plugin *loaded)
{
	(void)loaded;
	PanoramaInterface *iface = GetPanoramaInterface();

	if (iface != NULL) {
		string param;

		ReadAppParam();
		while (!s_appParam.empty()) {
			param = s_appParam;
			s_appParam = "";
			ReadAppParam();
		}
		iface->launch(param.c_str());
	}
	Framework::Instance();
}

static void OnPluginNotify(int32_t event, void *userdata)
{
	(void)userdata;
	if (event == PANORAMA_NOTIFY_EXIT)
		sceAppMgrDestroyAppByAppId(APP_ID_SELF);
}

int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;

	ReadAppParam();

	Framework::InitParam param;

	Framework::SampleInit(&param);
	param.mode = Framework::Mode_Application;
	param.surface_pool_size = PANORAMA_FRAMEWORK_POOL_SIZE;
	param.allow_button_control = true;

	Framework *framework = new Framework(param);

	if (framework != NULL) {
		framework->LoadCommonResourceAsync(OnCommonResourceLoaded);
		common::MainThreadCallList::Register(OnFrame, NULL);
		{
			Plugin::InitParam pluginParam;

			pluginParam.name = PANORAMA_PLUGIN_NAME;
			pluginParam.resource_file = PANORAMA_RESOURCE;
			pluginParam.private_heap_size = PANORAMA_PLUGIN_HEAP_SIZE;
			pluginParam.caller_name = PANORAMA_CALLER;
			pluginParam.set_param_func = PanoramaPluginSetParam;
			pluginParam.init_func = PanoramaPluginInit;
			pluginParam.start_func = PanoramaPluginStart;
			pluginParam.stop_func = PanoramaPluginStop;
			pluginParam.exit_func = PanoramaPluginExit;
			pluginParam.notify_callback = OnPluginNotify;
			if (Plugin::Find(PANORAMA_PLUGIN_NAME) == NULL)
				Plugin::LoadAsync(pluginParam, OnPluginLoaded, 0);
		}
		framework->Run();
		common::MainThreadCallList::Unregister(OnFrame, NULL);
		delete framework;
	}
	return 0;
}
