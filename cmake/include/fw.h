/*
 * Firmware selection, set by the build (cmake/fw.cmake).
 */

#pragma once

#ifndef FW_VERSION
#error "FW_VERSION not set; configure with -DFW=<id>"
#endif

#ifndef FW_DEBUG
#error "FW_DEBUG not set; cmake/fw/<id>.cmake sets it"
#endif

/*
 * Firmware type selectors: 1 for the active type, 0 otherwise. Always test with
 * `#if FW_TYPE_CEX` / `#if FW_TYPE_TOOL` (never `#ifdef`).
 *
 * 3.650.011-CEX is retail (FW_TYPE_CEX=1, FW_DEBUG=0), 3.650.011-TOOL is devkit
 * (FW_TYPE_TOOL=1, FW_DEBUG=0), and 4.000.000-DEBUG is the debug devkit build
 * (FW_TYPE_TOOL=1, FW_DEBUG=1). Select debug-build code with `FW_DEBUG` — never
 * by comparing `FW_VERSION`, which is only the version number the firmware carries.
 */
#ifndef FW_TYPE_CEX
#define FW_TYPE_CEX 0
#endif

#ifndef FW_TYPE_TOOL
#define FW_TYPE_TOOL 0
#endif

#define FW_SINCE(v)  (FW_VERSION >= (v))
#define FW_BEFORE(v) (FW_VERSION < (v))
