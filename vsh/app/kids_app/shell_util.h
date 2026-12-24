/*
 * The application's use of the shell: its events awaited, and the information bar. The names
 * "SceXuiShellUtil" and "SceXuiShellUtilOverall" are Sony's, the others ours.
 */
#ifndef KIDS_APP_SHELL_UTIL_H
#define KIDS_APP_SHELL_UTIL_H

#include <stdint.h>

int32_t XuiShellUtilInitialize();
void XuiShellUtilTerminate();
void XuiShowInfobar();

#endif
