/*
 * provider_main.cpp: exports and module globals for SceLibLocationProvider
 */
#define PROVIDER_EMIT_LSDB_KEYS_INIT
#include <stddef.h>
#include <scetypes.h>
#include <liblocation.h>
#include <allocator/heap_allocator.h>
#include <std/stdio.h>
#include "provider_internal.h"
#include "xps_controller.h"

paf::memory::HeapAllocator *g_locationHeap = NULL;
LocationTimerMgr *g_locationManager = NULL;
LocationLogger *g_locationLogger = NULL;
LocationSetting *g_locationConfig = NULL;
LocationXtra *g_locationXtra = NULL;
DriverManager *g_locationDevice = NULL;

extern const SceModuleThreadParam sce_module_start_thread_parameter = {
	4, 0x6A, 0x1000, 0, 0
};

extern const SceModuleThreadParam sce_module_stop_thread_parameter = {
	4, 0x6A, 0x1000, 0, 0
};

extern "C" {

int module_start(SceSize args, const void *argp)
{
	if (args != 24)
		return SCE_KERNEL_START_FAILED;

	const void *const *params = static_cast<const void *const *>(argp);

	g_locationHeap = static_cast<paf::memory::HeapAllocator *>(const_cast<void *>(params[0]));
	g_locationManager = static_cast<LocationTimerMgr *>(const_cast<void *>(params[1]));
	g_locationLogger = static_cast<LocationLogger *>(const_cast<void *>(params[2]));
	g_locationConfig = static_cast<LocationSetting *>(const_cast<void *>(params[3]));
	g_locationXtra = static_cast<LocationXtra *>(const_cast<void *>(params[4]));
	g_locationDevice = static_cast<DriverManager *>(const_cast<void *>(params[5]));
	return SCE_KERNEL_START_SUCCESS;
}

int module_stop(SceSize args, const void *argp)
{
	(void)args;
	(void)argp;
	return SCE_KERNEL_STOP_SUCCESS;
}

int SceLibLocationProvider_0CBB4331(void)
{
	int ret = Skyhook_open();

	if (ret != 0)
		sce_paf_printf_dummy();
	return ret;
}

int SceLibLocationProvider_2A97FD02(void)
{
	return Skyhook_close();
}

/* 0x8100715e */
void SceLibLocationProvider_8A796686(ProviderController *controller)
{
	HistoryScanManager::GetInstance()->Term();
	if (controller != NULL)
		delete controller;
}

/* 0x81007178 */
ProviderController *SceLibLocationProvider_836F5953(LocationProviderEventCallback callback)
{
	XpsController *controller = new (g_locationHeap) XpsController(callback);
	if (controller != NULL) {
		int err = controller->Init();
		HistoryScanManager *hsm = HistoryScanManager::GetInstance();
		if (err == 0)
			err = hsm->Init();
		if (err != 0) {
			hsm->Term();
			HistoryScanManager::GetInstance()->Term();
			delete controller;
			return NULL;
		}
	}
	return controller;
}

} /* extern "C" */
