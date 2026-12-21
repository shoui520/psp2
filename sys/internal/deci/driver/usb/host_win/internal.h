/*
 * SCE PSP2 DevKit USB Driver - Internal Definitions
 *
 * Reconstructed from sce_psp2_usb.dll (v1.80.0.0)
 */

#pragma once

#ifndef ARRAY_SIZE
#define ARRAY_SIZE(x) (sizeof(x) / sizeof(x[0]))
#endif

#include "wudfddi.h"
#include "specstrings.h"
#include "wudfusb.h"
#include "winioctl.h"
#include <stdio.h>

#include "public.h"

typedef class CLog *PCLog;
typedef class CMyDriver *PCMyDriver;
typedef class CMyDevice *PCMyDevice;
typedef class CMyQueue *PCMyQueue;

#define WPP_CONTROL_GUIDS                                                   \
    WPP_DEFINE_CONTROL_GUID(                                                \
        ScePsp2UsbTraceGuid, (82321acc,eb2e,45e3,8b17,cfe8dc28be05),        \
                                                                            \
        WPP_DEFINE_BIT(MYDRIVER_ALL_INFO)                                   \
        WPP_DEFINE_BIT(TEST_TRACE_DRIVER)                                   \
        WPP_DEFINE_BIT(TEST_TRACE_DEVICE)                                   \
        WPP_DEFINE_BIT(TEST_TRACE_QUEUE)                                    \
        )

#define WPP_FLAG_LEVEL_LOGGER(flag, level)                                  \
    WPP_LEVEL_LOGGER(flag)

#define WPP_FLAG_LEVEL_ENABLED(flag, level)                                 \
    (WPP_LEVEL_ENABLED(flag) &&                                             \
     WPP_CONTROL(WPP_BIT_ ## flag).Level >= level)

#define WPP_LEVEL_FLAGS_LOGGER(lvl, flags)                                  \
    WPP_LEVEL_LOGGER(flags)

#define WPP_LEVEL_FLAGS_ENABLED(lvl, flags)                                 \
    (WPP_LEVEL_ENABLED(flags) &&                                            \
     WPP_CONTROL(WPP_BIT_ ## flags).Level >= lvl)

//
// begin_wpp config
// FUNC Trace{FLAG=MYDRIVER_ALL_INFO}(LEVEL, MSG, ...);
// FUNC TraceEvents(LEVEL, FLAGS, MSG, ...);
// end_wpp
//

#define MYDRIVER_TRACING_ID      L"SCE\\UMDF\\Psp2Usb"
#define MYDRIVER_CLASS_ID        {0xdc10f744, 0x087c, 0x4657, {0x84, 0xbe, 0xfa, 0x87, 0x0c, 0x94, 0x37, 0x6f}}

#include "comsup.h"
#include "log.h"
#include "driver.h"
#include "device.h"
#include "queue.h"

__forceinline
#ifdef _PREFAST_
__declspec(noreturn)
#endif
VOID
WdfTestNoReturn(
    VOID
    )
{
}

#define WUDF_TEST_DRIVER_ASSERT(p)  \
{                                   \
    if (!(p))                       \
    {                               \
        DebugBreak();               \
        WdfTestNoReturn();          \
    }                               \
}

#define SAFE_RELEASE(p) { if ((p)) { (p)->Release(); (p) = NULL; } }
