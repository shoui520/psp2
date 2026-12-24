/*
 * The web browser opened at a page for a system application. Names ours.
 */
#ifndef WEB_BROWSER_H
#define WEB_BROWSER_H

#include <scetypes.h>
#include <apputil.h>

/* libSceAppUtil's sceAppUtilLaunchWebBrowser for a caller that did not initialize the library:
   the URI has the caller's application ID as well */
int WebBrowserLaunch(const SceAppUtilWebBrowserParam *param);

/* the parts of its URI: the place moved on, "appid=" and the caller's application ID added, and
   the name of an application, or of the caller with NULL */
void WebBrowserAdvanceUri(char **cursor, SceSize *length, SceSize count);
int WebBrowserAppendAppId(char **cursor, SceSize *length, const char *key, const char *assign,
			  const char *terminator, SceSize maxLength);
int WebBrowserGetAppName(char *name, SceSize size, const char *appName);

#endif
