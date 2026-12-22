/*
 * The WebKit process: it runs WebKit for the pages of one web UI process, which starts it and
 * draws them. Here are its environment, taken from the launch parameter, and the modules WebKit
 * needs. Sony's file name is not known; the names are ours.
 */
#include <stdlib.h>
#include <string.h>
#include <string>
#include <kernel.h>
#include <display.h>
#include <libsysmodule.h>
#include <net.h>
#include <libnetctl.h>
/* the C headers' checks, which C++03 has not */
#define _Static_assert(condition, message)
#include <kernel/appmgr.h>
#include <kernel/modulemgr_syscall.h>
#include <kernel/processmgr_driver.h>
#undef _Static_assert
#include "user_malloc.h"
#include "web_view_callback.h"

#define WEBCORE_PATH		"vs0:data/external/webcore/"
#define CERT_LIST_PATH		"vs0:data/external/cert/CA_LIST.cer"

extern "C" int sceAppMgrIsDevelopmentMode(void);
extern "C" int sceAppMgrConvertVs0UserDrivePath(const char *path, char *out, int outSize);
extern "C" int sceAppMgrGrowMemory3(SceSize size, unsigned int type);
/* ScePsp2Compat's */
extern "C" int setenv(const char *name, const char *value, int overwrite);
extern "C" char *getenv(const char *name);

#if WEBKITPROCESS_MINI
extern const char sceUserMainThreadName[] = "SceWebKitProcessMiniMain";
extern const char sceProcessName[] = "SceWebKitProcessMini";
#else
extern const char sceUserMainThreadName[] = "SceWebKitProcessMain";
extern const char sceProcessName[] = "SceWebKitProcess";
#endif
unsigned int sceLibcHeapExtendedAlloc = 1;
unsigned int sceLibcHeapSize = SCE_LIBC_HEAP_SIZE_EXTENDED_ALLOC_NO_LIMIT;

#define LAUNCH_PARAM_SIZE	1024
#define PATH_SIZE		1024
#define NET_MEMORY_SIZE		0x20000

/* nothing here sets it */
static volatile bool s_quit;
/* "NAME:value,...": the environment the web UI process gives */
static char s_launchParam[LAUNCH_PARAM_SIZE];
static char s_netMemory[NET_MEMORY_SIZE];

/* a vs0: path on the user's drive, when it is there instead */
static std::string ConvertPath(const std::string &path)
{
	std::string result(path);
	char *converted = new char[PATH_SIZE];

	if (sceAppMgrConvertVs0UserDrivePath(result.c_str(), converted, PATH_SIZE) == 0)
		result = converted;
	delete[] converted;
	return result;
}

/* the text up to the delimiter, both taken off the front */
static std::string TakeToken(std::string &text, const std::string &delimiter)
{
	int position = text.find(delimiter);

	if (position >= 0) {
		std::string token = text.substr(0, position);

		text = text.substr(position + delimiter.size());
		return token;
	}

	std::string token(text);

	text = std::string("");
	return token;
}

static void SetLaunchEnvironment()
{
	std::string param(s_launchParam);
	std::string nameEnd(":");
	std::string valueEnd(",");

	while (!param.empty()) {
		std::string name = TakeToken(param, nameEnd);
		std::string value = TakeToken(param, valueEnd);

		setenv(name.c_str(), value.c_str(), 1);
	}
}

/* the environment set, and the pages' channel made */
static void StartWebKit()
{
	setenv("WEBKIT_IGNORE_SSL_ERRORS", "1", 0);
	setenv("PSP2_DEBUG_WEB_PROXY_HOST", "192.168.0.134:8888", 0);
	setenv("WEBKIT_USER_AGENT", "Mozilla/5.0 (PlayStation Vita 1.60) AppleWebKit/531.22.8 "
		"(KHTML, like Gecko) Silk/3.2", 0);
	setenv("WEBKIT_THEME_PATH", ConvertPath(WEBCORE_PATH "theme").c_str(), 0);
	setenv("ICU_DATA", ConvertPath(WEBCORE_PATH "data/icu").c_str(), 0);

	char certPath[256];

	sceAppMgrConvertVs0UserDrivePath(CERT_LIST_PATH, certPath, sizeof(certPath));
	setenv("WEBKIT_NET_SERVERCERTS_PATH", certPath, 0);
	setenv("WEBKIT_NET_SKIP_CLEAR_SESSCOOKIE", NULL, 0);
	if (s_launchParam[0] != '\0')
		setenv("WEBKIT_NET_SKIP_CLEAR_SESSCOOKIE", "1", 0);
	SetLaunchEnvironment();

	int inspectorPort = strtoul(getenv("MANX_INSPECTOR_SERVER_PORT"), NULL, 10);

	if (inspectorPort > 0 && sceAppMgrIsDevelopmentMode()) {
		setenv("MANX_INSPECTOR_SERVER_PATH",
			ConvertPath(WEBCORE_PATH "remote-web-inspector").c_str(), 0);
		setenv("MANX_INSPECTOR_SERVER_PROCESS_NAME", "Web Browser", 0);
	}
	new BG::WebViewCallback(getenv("CONNECTION_POSTFIX"));
}

static SceUID LoadWebCoreModule(const std::string &name, int *result)
{
	std::string path = ConvertPath(std::string(WEBCORE_PATH) + name);

	return sceKernelLoadStartModule(path.c_str(), 0, NULL, 0, NULL, result);
}

int main()
{
	int moduleResult;

	/* the last one that is not empty */
	memset(s_launchParam, 0, sizeof(s_launchParam));
	for (;;) {
		char param[LAUNCH_PARAM_SIZE] = { 0 };

		if (sceAppMgrGetAppParam(param) != 0 || strlen(param) == 0)
			break;
		strncpy(s_launchParam, param, sizeof(s_launchParam));
	}

	sceSysmoduleLoadModule(SCE_SYSMODULE_NET);
	sceSysmoduleLoadModule(SCE_SYSMODULE_HTTP);

	SceNetInitParam netParam;

	netParam.memory = s_netMemory;
	netParam.size = sizeof(s_netMemory);
	netParam.flags = 0;
	sceNetInit(&netParam);
	sceNetCtlInit();
	LoadWebCoreModule("vita_jsextobj.suprx", &moduleResult);
	LoadWebCoreModule("ScePsp2Compat.suprx", &moduleResult);
	int hafnium = LoadWebCoreModule("SceHafnium.suprx", &moduleResult);

	if (hafnium > 0)
		setenv("ENABLE_HF", "true", 1);
	LoadWebCoreModule("SceWebKitModule.suprx", &moduleResult);
	sceKernelInhibitLoadingModule(0x30);
	if (sceKernelIsGameBudget())
		setenv("MEMORY_CACHE_CAPACITY", "64", 1);
	else
		setenv("RAM_SIZE", "58", 1);
	StartWebKit();
	while (!s_quit)
		sceDisplayWaitVblankStart();
	BG::WebViewCallback::Destroy();
	sceNetCtlTerm();
	sceNetTerm();
	sceSysmoduleUnloadModule(SCE_SYSMODULE_NET);
	return 0;
}

/* a game's budget is its own; any other is grown by megabytes in twos. When it cannot be, the
   views are told that this process is out of memory */
int user_malloc_grow_memory(SceSize size)
{
	if (sceKernelIsGameBudget())
		return -1;

	int error = sceAppMgrGrowMemory3((size + 0x1FFFFF) & ~0x1FFFFF, 3);

	if (error != 0) {
		BG::WebViewCallback *callback = BG::WebViewCallback::GetInstance();

		if (callback != NULL)
			callback->SendProcessExit();
	}
	return error;
}
