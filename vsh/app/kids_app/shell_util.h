/*
 * The application's use of the shell: its events awaited, and the information bar. The names
 * "SceXuiShellUtil" and "SceXuiShellUtilOverall" are Sony's, the others ours.
 */
#ifndef KIDS_APP_SHELL_UTIL_H
#define KIDS_APP_SHELL_UTIL_H

#include <stdint.h>

int32_t XuiShellUtilInitialize();
void XuiShellUtilTerminate();
#ifdef XUI_SHELL_UTIL_PS_BTN
void XuiShellUtilLockPsButton();
void XuiShellUtilUnlockPsButton();
#endif
void XuiShowInfobar();
#ifdef XUI_SHELL_UTIL_PANORAMA
void XuiHideInfobar();
int32_t XuiPowerTick(int32_t type);

class XuiShellUtilScope {
public:
	explicit XuiShellUtilScope(const char *name);
	~XuiShellUtilScope();
};
#endif

#endif
