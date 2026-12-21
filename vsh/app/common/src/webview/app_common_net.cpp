/*
 * Shared reference-counted network / SSL / HTTP / NetCtl initialization
 * helper statically linked by VSH WebView applications.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libhttp.h>
#include <libssl.h>
#include <net.h>
#include <libnetctl.h>
#include <kernel/sysmodule.h>
#include <std/string.h>
#ifdef APP_COMMON_NET_NP
#include <np.h>
#endif
#include "app_common_net.h"

extern "C" {
int SceNetCtl_AC326DB7(SceNetCtlCallback func, void *arg, int *cid);
int SceNetCtl_229EAA64(int cid);
int SceNetCtl_C33D7374(int code, SceNetCtlInfo *info);
}

namespace {

int s_netCtlDevice = -1;
int s_httpInitCount = 0;
#ifdef APP_COMMON_NET_NP
int s_npInitCount = 0;
#endif
AppCommonNetInitParam s_netParam;
int s_netCtlCid = 0;
uint8_t s_defaultNetMem[0x4000];

__attribute__((noinline)) void onNetCtlCallback(int eventType, void *arg)
{
	(void)arg;
	if (eventType > 5 && eventType <= 7) {
		SceNetCtlInfo info;
		if (SceNetCtl_C33D7374(2, &info) == 0)
			s_netCtlDevice = info.device;
	}
}

} /* namespace */

void appCommonNetSetParam(const AppCommonNetInitParam *param)
{
	sce_paf_memcpy(&s_netParam, param, sizeof(s_netParam));
}

int appCommonHttpInit(void)
{
	int ret = 0;

	if (s_httpInitCount == 0) {
		ret = sceSysmoduleLoadModule(SCE_SYSMODULE_HTTPS);
		if (ret < 0)
			return ret;

		SceNetInitParam param;
		if (s_netParam.netMemory != NULL) {
			param.memory = s_netParam.netMemory;
			param.size = s_netParam.netMemSize;
			param.flags = s_netParam.netFlags;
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

		ret = SceNetCtl_AC326DB7(onNetCtlCallback, NULL, &s_netCtlCid);
		if (ret < 0)
			return ret;

		SceNetCtlInfo info;
		if (SceNetCtl_C33D7374(2, &info) == 0)
			s_netCtlDevice = info.device;

		SceSize sslSize = (s_netParam.sslMemSize != 0) ? s_netParam.sslMemSize : 307200;
		ret = sceSslInit(sslSize);
		if (ret < 0)
			return ret;

		SceSize httpSize = (s_netParam.httpMemSize != 0) ? s_netParam.httpMemSize : 40960;
		ret = sceHttpInit(httpSize);
		if (ret < 0)
			return ret;
	}

	++s_httpInitCount;
	return ret;
}

int appCommonHttpTerm(void)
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

#ifdef APP_COMMON_NET_NP
int appCommonNpInit(void)
{
	int ret = 0;

	if (s_npInitCount == 0) {
		ret = appCommonHttpInit();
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

int appCommonNpTerm(void)
{
	int ret = 0;

	if (s_npInitCount == 1) {
		ret = sceNpTerm();
		if (ret < 0)
			return ret;
		ret = sceSysmoduleUnloadModule(SCE_SYSMODULE_NP);
		if (ret < 0)
			return ret;
		ret = appCommonHttpTerm();
		if (ret < 0)
			return ret;
	}

	--s_npInitCount;
	return ret;
}
#endif
