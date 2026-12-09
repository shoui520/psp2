/*
 * Self-contained PSP SDK controller header compatibility layer for ePSP MIPS light.prx.
 */

#ifndef NGP_KERMIT_PSP_CTRLSVC_H
#define NGP_KERMIT_PSP_CTRLSVC_H

#include <pspctrl.h>

#define SCE_CTRL_MODE_DIGITALANALOG PSP_CTRL_MODE_ANALOG
#define SCE_CTRL_SELECT             PSP_CTRL_SELECT
#define SCE_CTRL_START              PSP_CTRL_START
#define SCE_CTRL_UP                 PSP_CTRL_UP
#define SCE_CTRL_RIGHT              PSP_CTRL_RIGHT
#define SCE_CTRL_DOWN               PSP_CTRL_DOWN
#define SCE_CTRL_LEFT               PSP_CTRL_LEFT
#define SCE_CTRL_L                  PSP_CTRL_LTRIGGER
#define SCE_CTRL_R                  PSP_CTRL_RTRIGGER
#define SCE_CTRL_TRIANGLE           PSP_CTRL_TRIANGLE
#define SCE_CTRL_CIRCLE             PSP_CTRL_CIRCLE
#define SCE_CTRL_CROSS              PSP_CTRL_CROSS
#define SCE_CTRL_SQUARE             PSP_CTRL_SQUARE

#endif /* NGP_KERMIT_PSP_CTRLSVC_H */
