#include <kernel/sysmem/suspend.h>
#include <driver/gpio.h>
#include "update_internal.h"
#include <driver/ernie/syscon.h>
#include <sbl/sblaimgr.h>
#include <kernel/sysmem/dipsw.h>
#include <driver/power.h>
#include <driver/led.h>
#include "spkg.h"
#include <driver/dfmgr/cpup.h>

extern int updateSysconShutdownWorkaround;
extern int updateSysconFirmwareUpdateStarted;
#pragma weak sceLedSetMode

int SpkgUtilPowerControl(int operation, int flags)
{
	int (*volatile ledControl)(uint32_t led, uint32_t mode, const void *option);
	int result;

	UpdateUtilLockPupHeader();
	switch (operation) {
	case 0:
		result = SCE_SBL_US_ERROR_INVALID_ARGUMENT;
		if (flags & 2)
			result = SpkgUtilCpReboot();
		if (!(flags & 5))
			break;
		if (updateCpupConnected) {
			result = SpkgUtilCpReboot();
			break;
		}
		result = 0;
		if (!updateUseSysconPowerControl)
			break;
		if (updateSysconFirmwareUpdateStarted && !updateSysconShutdownWorkaround)
			scePowerRequestShutdown(1);
		else
			scePowerRequestColdReset();
		break;
	case 1:
		result = SCE_SBL_US_ERROR_INVALID_ARGUMENT;
		if (flags & 2)
			result = SpkgUtilCpShutdown(0);
		if (!(flags & 5))
			break;
		if (updateCpupConnected) {
			result = SpkgUtilCpShutdown(0);
			break;
		}
		result = 0;
		if (!updateUseSysconPowerControl)
			break;
		if (updateSysconFirmwareUpdateStarted && !updateSysconShutdownWorkaround)
			scePowerRequestShutdown(0);
		else
			scePowerRequestStandby();
		break;
	case 2:
		result = updateUseCpupService;
		if (result)
			result = sceDeci4pCpupExecCommand(0);
		if (flags & 1)
			result = SceKernelSuspendForDriver_4DF40893(0);
		break;
	case 3:
		result = updateUseCpupService;
		if (result)
			result = sceDeci4pCpupExecCommand(1);
		if (flags & 1)
			result = SceKernelSuspendForDriver_2BB92967(0);
		break;
	case 4:
		ledControl = sceLedSetMode;
		if (ledControl) {
			result = ledControl(2, SCE_LED_MODE_ON, NULL);
		} else {
			sceSysconCtrlLED(64, 1);
			sceGpioPortSet(0, 7);
			result = 0;
		}
		break;
	case 5:
		ledControl = sceLedSetMode;
		if (ledControl) {
			result = ledControl(2, SCE_LED_MODE_OFF, NULL);
		} else {
			sceSysconCtrlLED(64, 0);
			sceGpioPortClear(0, 7);
			result = 0;
		}
		break;
	case 6:
		result = SceGpioForDriver_372022A4(0, 7, 0);
		break;
	case 7:
		result = sceKernelPowerTick(flags);
		break;
	case 8:
		result = 0;
		if (!SceSblAIMgrForDriver_274663A0() && !SceSblAIMgrForDriver_3B638885())
			break;
		result = SCE_SBL_US_ERROR_POWER_RESTRICTED;
		if (sceKernelCheckDipsw(DIPSW_DECI))
			result = 0;
		break;
	default:
		UpdateUtilUnlockPupHeader();
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	}
	UpdateUtilUnlockPupHeader();
	return result;
}
