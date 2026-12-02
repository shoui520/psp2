/*
 * Firmware selection, set by the build (cmake/fw.cmake).
 */

#pragma once

#ifndef FW_VERSION
#error "FW_VERSION not set; configure with -DFW=<id>"
#endif

#ifndef FW_IS_400
#error "FW_IS_400 not set; cmake/fw/<id>.cmake sets it"
#endif

/*
 * The firmwares are chosen for their roles, not their age: 4.000.000-DEBUG is the build with the
 * most debug information (most likely a 3.65 debug build, whatever its number), 3.650.011-CEX the
 * retail build, and 3.650.011-TOOL the devkit build. FW_IS_400 selects the 4.00 build's code;
 * nothing selects it by comparing FW_VERSION, which is only the version number the firmware
 * carries.
 */
#define FW_SINCE(v)  (FW_VERSION >= (v))
#define FW_BEFORE(v) (FW_VERSION < (v))

/* development / debug firmware (TOOL, DEBUG) vs retail (CEX) */
#ifdef FW_TYPE_CEX
#define FW_DEVKIT 0
#else
#define FW_DEVKIT 1
#endif
