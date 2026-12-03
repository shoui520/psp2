/*
 * Network / SSL / HTTP / NP / Commerce2 reference-counted initialization
 * helpers (0x81002840..0x81002af0).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libhttp.h>
#include <libssl.h>
#include <net.h>
#include <libnetctl.h>
#include <sysmodule/sysmodule.h>
#include <std/string.h>
#include "grief_report_bg.h"

extern "C" {
int SceNetCtl_AC326DB7(SceNetCtlCallback func, void *arg, int *cid);
int SceNetCtl_229EAA64(int cid);
int SceNetCtl_C33D7374(int code, SceNetCtlInfo *info);
int sceNpInit(const void *optParam, void *unused);
int sceNpTerm(void);
int sceNpCheckCallback(void);
int sceNpCommerce2Init(void);
int sceNpCommerce2Term(int unused);
}

namespace {

int s_netCtlDevice = -1;
int s_httpInitCount = 0;
int s_npInitCount = 0;
int s_commerceInitCount = 0;
GriefNetInitConfig s_netCfg;
int s_netCtlCid = 0;
uint8_t s_defaultNetMem[0x4000];

void griefNetCtlCallback(int eventType, void *arg)
{
	(void)arg;
	if (eventType > 5 && eventType <= 7) {
		SceNetCtlInfo info;
		if (SceNetCtl_C33D7374(2, &info) == 0)
			s_netCtlDevice = info.device;
	}
}

inline int griefNetHttpTerm()
{
	int ret = 0;
	if (s_httpInitCount == 1) {
		ret = sceHttpTerm();
		if (ret < 0)
			return ret;
		ret = sceSslTerm();
		if (ret < 0)
			return ret;
		ret = SceNetCtl_229EAA64(s_netCtlCid);
		if (ret < 0)
			return ret;
		sceNetCtlTerm();
		ret = sceNetTerm();
		if (ret < 0)
			return ret;
		ret = sceSysmoduleUnloadModule(SCE_SYSMODULE_HTTPS);
		if (ret < 0)
			return ret;
	}
	--s_httpInitCount;
	return ret;
}

inline int griefNetNpInit()
{
	int ret = 0;
	if (s_npInitCount == 0) {
		ret = griefNetHttpInit();
		if (ret < 0)
			return ret;
		ret = sceSysmoduleLoadModule(SCE_SYSMODULE_NP);
		if (ret < 0)
			return ret;
		ret = sceNpInit(NULL, NULL);
		if (ret < 0)
			return ret;
	}
	++s_npInitCount;
	return ret;
}

} /* namespace */

void griefNetSetParam(const GriefNetInitConfig *cfg)
{
	sce_paf_memcpy(&s_netCfg, cfg, sizeof(s_netCfg));
}

int griefNetHttpInit(void)
{
	int ret = 0;
	if (s_httpInitCount == 0) {
		ret = sceSysmoduleLoadModule(SCE_SYSMODULE_HTTPS);
		if (ret < 0)
			return ret;

		SceNetInitParam param;
		if (s_netCfg.netMemory != NULL) {
			param.memory = s_netCfg.netMemory;
			param.size = s_netCfg.netMemSize;
			param.flags = s_netCfg.netFlags;
		} else {
			param.memory = s_defaultNetMem;
			param.size = sizeof(s_defaultNetMem);
			param.flags = 0;
		}

		ret = sceNetInit(&param);
		if (ret < 0)
			return ret;

		ret = sceNetCtlInit();
		if (ret < 0)
			return ret;

		ret = SceNetCtl_AC326DB7(griefNetCtlCallback, NULL, &s_netCtlCid);
		if (ret < 0)
			return ret;

		SceNetCtlInfo info;
		if (SceNetCtl_C33D7374(2, &info) == 0)
			s_netCtlDevice = info.device;

		SceSize sslSize = (s_netCfg.sslMemSize != 0) ? s_netCfg.sslMemSize : 307200;
		ret = sceSslInit(sslSize);
		if (ret < 0)
			return ret;

		SceSize httpSize = (s_netCfg.httpMemSize != 0) ? s_netCfg.httpMemSize : 40960;
		ret = sceHttpInit(httpSize);
		if (ret < 0)
			return ret;
	}
	++s_httpInitCount;
	return ret;
}

int griefNetNpTerm(void)
{
	int ret = 0;
	if (s_npInitCount == 1) {
		ret = sceNpTerm();
		if (ret < 0)
			return ret;
		ret = sceSysmoduleUnloadModule(SCE_SYSMODULE_NP);
		if (ret < 0)
			return ret;
		ret = griefNetHttpTerm();
		if (ret < 0)
			return ret;
	}
	--s_npInitCount;
	return ret;
}

int griefNetCommerceInit(void)
{
	int ret = 0;
	if (s_commerceInitCount == 0) {
		ret = griefNetNpInit();
		if (ret < 0)
			return ret;
		ret = sceSysmoduleLoadModule(SCE_SYSMODULE_NP_COMMERCE2);
		if (ret < 0)
			return ret;
		ret = sceNpCommerce2Init();
		if (ret < 0)
			return ret;
	}
	++s_commerceInitCount;
	return ret;
}

void griefNetCommerceTerm(void)
{
	if (s_commerceInitCount == 1) {
		if (sceNpCommerce2Term(0) < 0)
			return;
		if (sceSysmoduleUnloadModule(SCE_SYSMODULE_NP_COMMERCE2) < 0)
			return;
		if (griefNetNpTerm() < 0)
			return;
	}
	--s_commerceInitCount;
}

int griefNetIsCommerceInitialized(void)
{
	return s_commerceInitCount != 0;
}

int griefNetCheckCallback(void)
{
	if (s_httpInitCount > 0)
		sceNetCtlCheckCallback();
	if (s_npInitCount > 0)
		return sceNpCheckCallback();
	return 0;
}
