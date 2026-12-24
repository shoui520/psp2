/*
 * WebBrowserLaunch (web_browser.h), after libSceAppUtil's sceAppUtilLaunchWebBrowser.
 */
#include <stddef.h>
#include <scetypes.h>
#include <sceerror.h>
#include <kernel/libkernel.h>
#include <kernel/threadmgr.h>
#include <kernel/iofilemgr.h>
#include <libkernel/libkernel.h>
#include <appmgr.h>
#include <apputil.h>
#include <kernel/appmgr.h>
#include "../common/src/apputil/apputil_private.h"
#include "web_browser.h"

/* the longest page or search */
#define WEB_BROWSER_STR_MAX	960
#define APP_NAME_SIZE		16

/* the URI's schemes: the browser over the application, or by itself, and how each is launched */
#define LAUNCH_MODE_SCHEME_MASK	0x3
#define LAUNCH_FLAGS_APP0	0x20000
#define LAUNCH_FLAGS_APP1	0x60000
/* what the URI has: a page, or a search */
#define LAUNCH_MODE_OPEN_MASK	0x3c
#define LAUNCH_MODE_OPEN_URL	0
#define LAUNCH_MODE_OPEN_SEARCH	4

int WebBrowserLaunch(const SceAppUtilWebBrowserParam *param)
{
	char part[WEBBROWSER_URI_PART_SIZE];
	char uri[WEBBROWSER_URI_SIZE];
	char *cursor = uri;
	SceSize length = 0;
	const char *prefix;
	SceSize prefixLength;
	int launchFlags;
	int ret;

	sceClibMemsetChk(uri, 0, sizeof(uri), sizeof(uri));
	sceClibMemsetChk(part, 0, sizeof(part), sizeof(part));
	if (param == NULL)
		return SCE_APPUTIL_ERROR_PARAMETER;
	if (param->wbstr == NULL)
		return SCE_APPUTIL_ERROR_PARAMETER;
	ret = sceClibStrnlen((const char *)param->wbstr, WEB_BROWSER_STR_MAX);
	if (ret > WEB_BROWSER_STR_MAX)
		return SCE_APPUTIL_ERROR_PARAMETER;
	if ((SceUInt32)ret != param->wbstrLength)
		return SCE_APPUTIL_ERROR_PARAMETER;
	if (getFreeStackSize() < APPUTIL_LAUNCH_STACK_SIZE)
		return SCE_KERNEL_ERROR_ILLEGAL_STACK_SIZE;
	switch (param->launchMode & LAUNCH_MODE_SCHEME_MASK) {
	case 0:
		prefix = "wbapp0:";
		launchFlags = LAUNCH_FLAGS_APP0;
		break;
	case 1:
		prefix = "wbapp1:";
		launchFlags = LAUNCH_FLAGS_APP1;
		break;
	default:
		return SCE_APPUTIL_ERROR_PARAMETER;
	}
	sceClibStrncpy(cursor, prefix, 7);
	WebBrowserAdvanceUri(&cursor, &length, 7);
	if (WebBrowserAppendAppId(&cursor, &length, "appid", "=", "^", WEB_BROWSER_STR_MAX) != 0)
		return SCE_APPUTIL_ERROR_PARAMETER;
	switch (param->launchMode & LAUNCH_MODE_OPEN_MASK) {
	case LAUNCH_MODE_OPEN_URL:
		prefix = "openurl?";
		prefixLength = 8;
		break;
	case LAUNCH_MODE_OPEN_SEARCH:
		prefix = "search?";
		prefixLength = 7;
		break;
	default:
		return SCE_APPUTIL_ERROR_PARAMETER;
	}
	sceClibStrncpy(cursor, prefix, prefixLength);
	WebBrowserAdvanceUri(&cursor, &length, prefixLength);
	ret = sceClibSnprintf(part, sizeof(part), "%s%u&%s", "len=", param->wbstrLength, "str=");
	if (ret < 0)
		return SCE_APPUTIL_ERROR_PARAMETER;
	sceClibStrncpy(cursor, part, ret);
	WebBrowserAdvanceUri(&cursor, &length, ret);
	sceClibStrncpy(cursor, (const char *)param->wbstr, param->wbstrLength);
	return sceAppMgrLaunchAppByUri(launchFlags, uri);
}

void WebBrowserAdvanceUri(char **cursor, SceSize *length, SceSize count)
{
	*cursor += count;
	*length += count;
}

/* the text, no longer than maxLength, added to the URI */
static inline void AppendUri(char **cursor, SceSize *length, const char *text, SceSize maxLength)
{
	SceSize count = sceClibStrnlen(text, maxLength);

	sceClibStrncpy(*cursor, text, count);
	*cursor += count;
	*length += count;
}

int WebBrowserAppendAppId(char **cursor, SceSize *length, const char *key, const char *assign,
			  const char *terminator, SceSize maxLength)
{
	AppendUri(cursor, length, key, maxLength);
	AppendUri(cursor, length, assign, maxLength);

	char name[APP_NAME_SIZE] = { 0 };
	int ret = WebBrowserGetAppName(name, sizeof(name), NULL);

	AppendUri(cursor, length, name, maxLength);
	AppendUri(cursor, length, terminator, maxLength);
	return ret;
}

/* the name of the application, or of the caller with NULL */
int WebBrowserGetAppName(char *name, SceSize size, const char *appName)
{
	SceAppMgrAppStatus status;

	sceClibMemset(&status, 0, sizeof(status));

	int ret = sceAppMgrGetStatusByName(appName, &status);

	sceClibStrncpy(name, status.appName, size);
	return ret;
}
