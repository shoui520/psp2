/*
 * content_manager_net.cpp: Network, SSL, HTTP, and NP initialization/teardown
 * for SceContentManager (0x8100D1F6..0x8100D38C in 3.650.011-TOOL).
 */
#include <scetypes.h>
#include <kernel/sysmodule.h>
#include <net/net.h>
#include <libnetctl.h>
#include <libssl.h>
#include <libhttp.h>
#include <np.h>
#include <std/stdlib.h>

#define CM_NET_POOL_SIZE	0x8000u
#define CM_SSL_POOL_SIZE	0x4B000u
#define CM_HTTP_POOL_SIZE	0x14000u

static void *s_netPool = NULL;
static bool s_npInited = false;
static bool s_netInited = false;
static bool s_netCtlInited = false;
static bool s_httpInited = false;
static bool s_sslInited = false;

int contentManagerNetInit(void)
{
	s_sslInited = false;
	s_httpInited = false;
	s_netCtlInited = false;
	s_netInited = false;
	s_npInited = false;

	int ret = sceSysmoduleLoadModule(SCE_SYSMODULE_HTTPS);
	if (ret != 0)
		return ret;
	ret = sceSysmoduleLoadModule(SCE_SYSMODULE_NP_COMMERCE2);
	if (ret != 0)
		return ret;
	ret = sceSysmoduleLoadModule(SCE_SYSMODULE_NP_UTILITY);
	if (ret != 0)
		return ret;

	SceNetInitParam param;
	param.size = CM_NET_POOL_SIZE;
	if (s_netPool == NULL)
		s_netPool = sce_paf_malloc(CM_NET_POOL_SIZE);
	param.memory = s_netPool;
	param.flags = 0;

	s_netInited = (sceNetInit(&param) != 0);

	ret = sceNetCtlInit();
	if (ret != 0)
		return ret;
	s_netCtlInited = true;

	ret = sceSslInit(CM_SSL_POOL_SIZE);
	if (ret < 0)
		return ret;
	s_sslInited = true;

	ret = sceHttpInit(CM_HTTP_POOL_SIZE);
	if (ret < 0)
		return ret;
	s_httpInited = true;

	sceNpInit(NULL, NULL);
	s_npInited = true;
	return 0;
}

int contentManagerNetTerm(void)
{
	if (s_npInited)
		sceNpTerm();
	if (s_httpInited)
		sceHttpTerm();
	if (s_sslInited)
		sceSslTerm();
	if (s_netCtlInited)
		sceNetCtlTerm();
	if (s_netInited)
		sceNetTerm();

	if (s_netPool != NULL) {
		sce_paf_free(s_netPool);
		s_netPool = NULL;
	}

	sceSysmoduleUnloadModule(SCE_SYSMODULE_NP_UTILITY);
	sceSysmoduleUnloadModule(SCE_SYSMODULE_NP_COMMERCE2);
	sceSysmoduleUnloadModule(SCE_SYSMODULE_HTTPS);
	return 0;
}
