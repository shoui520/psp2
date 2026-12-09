/*
 * Self-contained PSP SDK kernel header compatibility layer for ePSP MIPS light.prx.
 */

#ifndef NGP_KERMIT_PSP_KERNEL_H
#define NGP_KERMIT_PSP_KERNEL_H

#include <pspkernel.h>

#define SCE_MODULE_INFO(name, attr, major, minor) \
	PSP_MODULE_INFO(#name, (attr), (major), (minor))

#endif /* NGP_KERMIT_PSP_KERNEL_H */
