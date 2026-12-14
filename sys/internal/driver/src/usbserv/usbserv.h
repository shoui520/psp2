#pragma once
#include <stdint.h>
#include <driver/usbd.h>
#include <sbl/sblaimgr.h>
#include <kernel/sysmem/debug.h>
#include <driver/pervasive.h>
#include <driver/pwm.h>
#include <driver/gpio.h>
#include <driver/ernie/syscon.h>
#include <kernel/threadmgr_driver.h>
#include <kernel/sysmem/suspend.h>
#include <kernel/sysmem/sysevent.h>
#include <kernel/sysmem/procevent.h>
#include <kernel/sysmem/sysroot.h>
#include <kernel/modulemgr_driver.h>
#include <driver/udcd.h>
#include <driver/usbserv.h>

/* Names unknown: hardware operations identified by their import NIDs. */
