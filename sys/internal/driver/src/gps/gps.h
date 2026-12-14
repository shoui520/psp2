/* SceGps private interfaces; Sony names are unknown for the driver exports. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <kernel/sysmem/cpu.h>
#include <kernel/sysmem/sysclib.h>
#include <kernel/threadmgr_driver.h>
#include <kernel/sysmem/sysmem.h>
#include <kernel/error.h>
#include <driver/gps.h>
#include <kernel/sysmem/qafmgr.h>
#include <kernel/sysmem/sysevent.h>
#include <kernel/sysmem/pmmgr.h>
#include <kernel/acmgr.h>
#include <driver/rtc.h>
#include <sbl/sblpostssmgr.h>
int SceGpsForDriver_092AD9BF(unsigned device, const char *sentence, unsigned size);
int _sceGpsOpen(int callback);
int _sceGpsClose(void);
int _sceGpsStart(unsigned mode);
int _sceGpsStop(void);
int _sceGpsIoctl(unsigned command, void *data, unsigned size, const unsigned *args);
int _sceGpsSelectDevice(unsigned device);
int _sceGpsResumeCallback(void);
int _sceGpsGetState(unsigned *state);
int _sceGpsGetData(void *location, void *satellites);
int _sceGpsGetDeviceInfo(void *info);
int _sceGpsIsDevice(void);
