/*
 * Shared reference-counted network / SSL / HTTP / NetCtl initialization
 * helper statically linked by VSH WebView applications.
 */
#ifndef VSH_APP_COMMON_WEBVIEW_APP_COMMON_NET_H
#define VSH_APP_COMMON_WEBVIEW_APP_COMMON_NET_H

#include <stdint.h>
#include <scetypes.h>

struct AppCommonNetInitParam {
	void *netMemory;
	SceSize netMemSize;
	int32_t netFlags;
	SceSize sslMemSize;
	SceSize httpMemSize;
};

void appCommonNetSetParam(const AppCommonNetInitParam *param);
int appCommonHttpInit(void);
int appCommonHttpTerm(void);

#endif
