/*
 * SceStoreCheckoutPlugin (vs0:sys/external/store_checkout_plugin.suprx)
 * Module entry points and paf::Plugin interface (0x81000000..0x8100096B).
 */
#define PAF_VECTOR_NOINLINE_ASSIGN_STRING
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <appmgr.h>
#include <libkernel/libkernel.h>
#include <kernel/modulemgr.h>
#include <framework.h>
#include <module/module.h>
#include <plugin.h>
#include <std/new>
#include <std/string.h>
#include <thread/thread.h>
#include "checkout_commerce.h"
#include "checkout_data.h"
#include "checkout_manager.h"
#include "checkout_psm_xml.h"
#include "store_checkout_plugin.h"

PAF_VECTOR_NOINLINE_COPY(int)
PAF_VECTOR_NOINLINE_ASSIGN(paf::string)

extern "C" {
#include "../../../paf/src/std/stdc++/atexit.h"

int sceShellUtilInitEvents(int unk);
int SceShellUtilUketorne_FB551721(void);

void *__dso_handle;
extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);
}

struct CheckoutPluginActionParam {
	SceUInt32 sdkVersion;
	SceUInt32 flags;
	SceInt32 type;
	paf::vector<paf::string> skuIds;
	SceUInt32 skuNum;
	paf::vector<paf::string> productIds;
	SceInt32 productCount;
	paf::vector<SceInt32> entitlementIds;
	bool useCustomAddress;
	paf::string stringA;
	paf::string stringB;
	paf::string stringC;
	paf::string stringD;
	paf::string stringE;
	SceInt32 serviceOption;
	paf::string serviceId;
	SceInt32 detailOption;
	paf::string detailTitle;
	paf::string detailSubtitle;
	paf::string detailDescription;
	paf::string extraA;
	paf::string extraB;
	paf::string extraC;
};

typedef char CheckoutPluginActionParamSizeCheck[sizeof(CheckoutPluginActionParam) == 224 ? 1 : -1];

struct StoreCheckoutPluginFullInterface {
	void (*reserved)(void);
	void (*abort)(void);
	SceInt32 (*start)(SceInt32 mode, CheckoutPluginActionParam *param);
	void (*setResultCallback)(StoreCheckoutPluginResultCallback callback);
	void (*setBgColor)(const paf::math::v4 *color);
	void (*setDimmerColor)(const paf::math::v4 *color);
	uint32_t (*getCommerceSessionId)(void);
	void (*closePasswordDialog)(void);
};

static CheckoutManager *s_manager = NULL;
static Locale s_savedLocale = (Locale)-1;

static const char *s_skuIdPtrs[16];
static const char *s_productIdPtrs[16];
static SceInt32 s_entitlementIdBuf[16];
static CheckoutPluginActionParam s_actionParam;

static void checkoutPluginSetParam(paf::Plugin::InitParam2 *param)
{
	(void)param;
}

static int32_t checkoutDetectMode(paf::Plugin *plugin)
{
	int32_t mode = 0;
	if (sce_paf_strcmp(plugin->m_caller_name.c_str(), "store_browser_plugin") == 0) {
		mode = 1;
		struct {
			uint32_t header[3];
			char titleId[116];
		} appStatus;
		if (sceAppMgrGetStatusByAppId(-2, &appStatus) == 0) {
			if (sce_paf_strcmp(appStatus.titleId, "NPXS10033") == 0) {
				mode = 0x101;
			} else if (sce_paf_strcmp(appStatus.titleId, "NPXS10034") == 0) {
				mode = 1;
			} else if (sce_paf_strcmp(appStatus.titleId, "NPXS10035") == 0) {
				mode = 0x101;
			} else if (sce_paf_strcmp(appStatus.titleId, "NPXS10002") == 0) {
				mode = 1;
			} else {
				mode = 1;
			}
		}
	} else if (sce_paf_strcmp(plugin->m_caller_name.c_str(), "store_checkout_dialog_plugin") == 0) {
		mode = 0x100;
	}
	return mode;
}

static void checkoutInterfaceReserved(void)
{
}

static void checkoutInterfaceAbort(void)
{
	if (s_manager != NULL)
		s_manager->Abort(2, false);
}

static SceInt32 checkoutInterfaceStart(SceInt32 mode, CheckoutPluginActionParam *param)
{
	if (s_manager != NULL) {
		CheckoutStartParam startParam;
		sce_paf_memset(&startParam, 0, sizeof(startParam));
		startParam.sdkVersion = 0;
		startParam.flags = 0;
		startParam.type = 0;
		startParam.skuIds = NULL;
		startParam.skuCount = 0;
		startParam.productIds = NULL;
		startParam.productCount = 0;
		startParam.entitlementIds = NULL;
		startParam.flagPtr = NULL;
		startParam.stringPtr = NULL;
		startParam.serviceId = NULL;
		startParam.extraA = NULL;
		startParam.extraB = NULL;
		startParam.extraC = NULL;

		if (param != NULL) {
			s_actionParam = *param;
			startParam.sdkVersion = s_actionParam.sdkVersion;
			uint32_t compiledSdk = SceLibKernel_9F793F84();
			if (compiledSdk >= 0x1600000u) {
				startParam.sdkVersion = compiledSdk;
			} else if (startParam.sdkVersion == 0) {
				SceKernelSystemSwVersion fwInfo;
				fwInfo.size = sizeof(fwInfo);
				if (sceKernelGetSystemSwVersion(&fwInfo) < 0) {
					fwInfo.version = (uint32_t)-1;
					fwInfo.versionExtra = (uint32_t)-1;
				}
				startParam.sdkVersion = fwInfo.version;
			}

			startParam.flags = s_actionParam.flags;
			startParam.type = s_actionParam.type;
			uint32_t skuSize = s_actionParam.skuIds.size();
			if (skuSize != 0) {
				for (uint32_t i = 0; i < skuSize && i < 16; ++i)
					s_skuIdPtrs[i] = s_actionParam.skuIds[i].c_str();
				startParam.skuIds = s_skuIdPtrs;
			}
			startParam.skuCount = s_actionParam.skuNum;

			uint32_t prodSize = s_actionParam.productIds.size();
			if (prodSize != 0) {
				for (uint32_t i = 0; i < prodSize && i < 16; ++i) {
					s_productIdPtrs[i] = s_actionParam.productIds[i].c_str();
					s_entitlementIdBuf[i] = s_actionParam.entitlementIds[i];
				}
				startParam.productIds = s_productIdPtrs;
				startParam.entitlementIds = s_entitlementIdBuf;
			}
			startParam.productCount = s_actionParam.productCount;
			startParam.flagPtr = &s_actionParam.useCustomAddress;
			startParam.stringPtr = &s_actionParam.stringA;
			if (s_actionParam.serviceId.size() != 0)
				startParam.serviceId = s_actionParam.serviceId.c_str();
			startParam.extraA = s_actionParam.extraA.c_str();
			startParam.extraB = s_actionParam.extraB.c_str();
			startParam.extraC = s_actionParam.extraC.c_str();

			if (s_actionParam.detailOption == 1) {
				CheckoutDetailData *detail = CheckoutGetDetailData();
				if (detail != NULL) {
					detail->title = CheckoutToUpper(
						paf::string(s_actionParam.detailTitle.c_str()));
					detail->subtitle = CheckoutToUpper(
						paf::string(s_actionParam.detailSubtitle.c_str()));
					detail->description = CheckoutToUpper(
						paf::string(s_actionParam.detailDescription.c_str()));
					detail->optionMode = 1;
				}
			}

			if (mode == 11) {
				mode = 3;
				startParam.flags |= 0x40000000u;
			} else if (mode == 4) {
				mode = 3;
				startParam.flags |= 0x20000000u;
			} else if (mode == 10) {
				mode = 3;
				startParam.flags |= 0x10000000u;
			}
		}
		s_manager->Start(mode, &startParam);
	}
	return 0;
}

static void checkoutInterfaceSetResultCallback(StoreCheckoutPluginResultCallback callback)
{
	if (s_manager != NULL)
		s_manager->m_resultCallback = (void *)callback;
}

static void checkoutInterfaceSetBgColor(const paf::math::v4 *color)
{
	if (s_manager != NULL)
		s_manager->m_bgColor = *color;
}

static void checkoutInterfaceSetDimmerColor(const paf::math::v4 *color)
{
	if (s_manager != NULL)
		s_manager->m_dimmerColor = *color;
}

static uint32_t checkoutInterfaceGetCommerceSessionId(void)
{
	if (s_manager != NULL && s_manager->m_commerceClient != NULL)
		return (uint32_t)s_manager->m_commerceClient->m_ctxHandle;
	return 0;
}

static void checkoutInterfaceClosePasswordDialog(void)
{
	if (s_manager != NULL && s_manager->HasPasswordDialog()) {
		if (paf::thread::ThreadIDCache::Check(paf::thread::ThreadIDCache::Type_Main)) {
			s_manager->ClosePasswordDialog();
		} else {
			paf::thread::CallQueue::main_thread_callqueue.Enqueue(
				"CheckoutPasswordDialogClose",
				CheckoutManager::OnClosePasswordDialogCallback, s_manager);
		}
	}
}

static StoreCheckoutPluginFullInterface s_pluginInterface = {
	checkoutInterfaceReserved,
	checkoutInterfaceAbort,
	checkoutInterfaceStart,
	checkoutInterfaceSetResultCallback,
	checkoutInterfaceSetBgColor,
	checkoutInterfaceSetDimmerColor,
	checkoutInterfaceGetCommerceSessionId,
	checkoutInterfaceClosePasswordDialog,
};

static void checkoutPluginInit(paf::Plugin *plugin)
{
	sceShellUtilInitEvents(0);
	s_savedLocale = paf::Framework::Instance()->GetLocale();
	plugin->SetInterface(1, &s_pluginInterface);

	int32_t ctxId = (int32_t)plugin->GetArg("ctx_id", NULL);
	int32_t sessionId = (int32_t)plugin->GetArg("session_id", NULL);
	int32_t heapAlloc = (int32_t)plugin->GetArg("heap_allocator", NULL);
	int32_t surfacePool = (int32_t)plugin->GetArg("surface_pool", NULL);
	int32_t textSurfacePool = (int32_t)plugin->GetArg("text_surface_pool", NULL);
	int32_t resultCb = (int32_t)plugin->GetArg("result", NULL);
	int32_t mode = checkoutDetectMode(plugin);

	s_manager = new CheckoutManager(plugin, (uint32_t)ctxId, (uint32_t)sessionId,
					(paf::memory::HeapAllocator *)heapAlloc,
					(paf::graph::SurfacePool *)surfacePool,
					(paf::graph::SurfacePool *)textSurfacePool,
					NULL, 0, mode);
	if (s_manager != NULL)
		s_manager->m_resultCallback = (void *)resultCb;
}

static void checkoutPluginStart(paf::Plugin *plugin)
{
	int32_t action = (int32_t)plugin->GetArg("action", NULL);
	if (action != 0) {
		CheckoutPluginActionParam *actionParam =
			(CheckoutPluginActionParam *)(int32_t)plugin->GetArg("action_param", NULL);
		checkoutInterfaceStart(action, actionParam);
	}
}

static void checkoutPluginStop(paf::Plugin *plugin)
{
	(void)plugin;
	if (s_manager != NULL)
		s_manager->Stop();
}

static void checkoutPluginExit(paf::Plugin *plugin)
{
	(void)plugin;
	if (s_manager != NULL) {
		s_manager->OnExit();
		if (s_manager != NULL)
			delete s_manager;
		s_manager = NULL;
	}
	paf::Framework::Instance()->SetCommonResourceLocale(s_savedLocale);
	SceShellUtilUketorne_FB551721();
}

static paf::Plugin::ModuleInterface s_moduleInterface = {
	checkoutPluginSetParam,
	checkoutPluginInit,
	checkoutPluginStart,
	checkoutPluginStop,
	checkoutPluginExit,
};

__attribute__((noinline))
static void checkoutModuleInit(paf::Module *mod)
{
	mod->SetInterface(1, &s_moduleInterface);
}

extern "C" int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	__dso_handle = &__dso_handle;
	for (void (**p)(void) = __start__Zpreinit_array; p < __stop__Zpreinit_array; ++p) {
		if (*p != NULL)
			(*p)();
	}
	for (void (**p)(void) = __start__Zinit_array; p < __stop__Zinit_array; ++p) {
		if (*p != NULL)
			(*p)();
	}
	checkoutModuleInit(*(paf::Module *const *)argp);
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	__cxa_finalize(&__dso_handle);
	return 0;
}
