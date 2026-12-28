// Commerce initialization and callback polling share the HTTP and NP reference counts.
#include "webview/app_common_net.cpp"
#include "app_common_net.h"

extern "C" {
int sceNpCommerce2Init(void);
int sceNpCommerce2Term(void);
}

static int s_commerce2InitCount = 0;

int appCommonNpCommerce2Init(void)
{
	int ret = 0;

	if (s_commerce2InitCount == 0) {
		ret = appCommonNpInit();
		if (ret < 0)
			return ret;
		ret = sceSysmoduleLoadModule(SCE_SYSMODULE_NP_COMMERCE2);
		if (ret < 0)
			return ret;
		ret = sceNpCommerce2Init();
		if (ret < 0)
			return ret;
	}

	++s_commerce2InitCount;
	return ret;
}

int appCommonNpCommerce2Term(void)
{
	int ret = 0;

	if (s_commerce2InitCount == 1) {
		ret = sceNpCommerce2Term();
		if (ret < 0)
			return ret;
		ret = sceSysmoduleUnloadModule(SCE_SYSMODULE_NP_COMMERCE2);
		if (ret < 0)
			return ret;
		ret = appCommonNpTerm();
		if (ret < 0)
			return ret;
	}

	--s_commerce2InitCount;
	return ret;
}

void appCommonNpCheckCallback(void)
{
	if (s_httpInitCount > 0)
		sceNetCtlCheckCallback();
	if (s_npInitCount > 0)
		sceNpCheckCallback();
}
