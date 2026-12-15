/*
 * ScePower (os0:kd/bootimage/power): ScePowerForDriver, the power service's exports, each declared
 * once with its definition as the prototype.
 */
#pragma once

#include <scetypes.h>
#include <stdint.h>
#include <kernel/sysmem/suspend.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*PowerWirelessCallback)(int enabled, void *argument);
typedef void (*PowerProcessFlagsCallback)(SceUID pid, uint32_t flags, void *argument);
/* name unknown: told when a process goes idle (elapsed ticks) or wakes (0) */
/*
 * Called (pid, elapsed, argument) when a process's idle state resets and
 * (pid, elapsed low, argument, elapsed high) when it expires: Sony's calls
 * differ in arity, so the type is unprototyped.
 */
typedef int (*PowerProcessIdleCallback)();

/* scePowerSetBatteryFakeStatus's argument */
struct PowerBatteryFakeStatus {
	uint32_t size;
	uint32_t remainingCapacity;
	uint32_t fullCapacity;
	uint32_t duration;
};

/* vitasdk: kscePowerSetIdleCallback */
int scePowerSetIdleCallback(uint32_t timerId, uint32_t tickFlags, uint64_t interval,
			      PowerIdleCallback callback, void *argument);
/* vitasdk: kscePowerSetProcessIdleCallback */
int scePowerSetProcessIdleCallback(PowerProcessIdleCallback callback, void *argument);
/* vitasdk: kscePowerSetBatteryFakeStatus */
int scePowerSetBatteryFakeStatus(const volatile struct PowerBatteryFakeStatus *status);

int scePowerRegisterCallback(SceUID callbackId);
int scePowerSetCameraBusClockFrequency(int mhz);
/* vitasdk: kscePowerSetIdleTimer */
int scePowerSetIdleTimer(uint32_t timerId, uint64_t interval);
uint32_t scePowerGetWakeupFactor(void);	/* vitasdk: kscePowerGetWakeupFactor */
uint32_t scePowerGetDisplayMaxBrightness(void);	/* vitasdk: kscePowerGetDisplayMaxBrightness */
int scePowerIsPowerOnline(void);
int ScePowerForDriver_FE35B73D(PowerWirelessCallback callback, void *argument);
int ScePowerForDriver_B24263F0(unsigned int index,
	PowerProcessFlagsCallback callback, void *argument);
SceUInt32 scePowerGetDisplayActive(void);

int scePowerGetUsingWirelessProc(SceUID pid);
int ScePowerForDriver_711C68DF(void (*before)(uint32_t, uint32_t, int, void *), void *beforeArgument,
			      void (*after)(uint32_t, uint32_t, int, void *), void *afterArgument);
int ScePowerForDriver_8C0D2051(uint32_t *out);
int scePowerSetWakeupCondition(uint32_t mask, int enabled);
int scePowerBatteryDisableUsbCharging(void);	/* vitasdk: kscePowerBatteryDisableUsbCharging */
uint32_t scePowerBatteryEnableUsbCharging(void);	/* vitasdk: kscePowerBatteryEnableUsbCharging */
int scePowerBatterySetUsbStatus(uint32_t status);	/* vitasdk: kscePowerBatterySetUsbStatus */
int scePowerBatteryStopUsbCharging(void);	/* vitasdk: kscePowerBatteryStopUsbCharging */
int scePowerGetGpuClockFrequencyInternal(uint32_t *first, uint32_t *second);
int scePowerGetGpuClockFrequencyProc(SceUID pid);	/* vitasdk: kscePowerGetGpuClockFrequencyProc */
uint32_t scePowerGetVeneziaClockFrequency(void);	/* vitasdk: kscePowerGetVeneziaClockFrequency */
int ScePowerForDriver_08951418(void);	/* vitasdk: kscePowerRequestHibernate */
int scePowerRequestShutdown(uint32_t argument);
int scePowerSetCompatClockFrequency(int frequency);
int scePowerSetGpuClockFrequencyInternal(int first, int second);
/* vitasdk: kscePowerSetGpuClockFrequencyProc */
int scePowerSetGpuClockFrequencyProc(SceUID pid, int frequency);
int scePowerSetPowerSwModeForUser(uint32_t mode);	/* vitasdk: kscePowerSetPowerSwMode */
int scePowerSetPowerSwMode(uint32_t mode);	/* vitasdk: kscePowerSetPowerSwMode2 */
int scePowerSetPsButtonPushTime(uint32_t time);	/* vitasdk: kscePowerSetPsButtonPushTime */
int scePowerSetStandbyButtonPushTime(uint32_t time);	/* vitasdk: kscePowerSetStandbyButtonPushTime */
int scePowerSetVeneziaClockFrequency(int frequency);	/* vitasdk: kscePowerSetVeneziaClockFrequency */
int scePowerSetVipClockFrequency(int frequency);	/* vitasdk: kscePowerSetVipClockFrequency */
int scePowerTick(uint32_t mask);	/* vitasdk: kscePowerTick */
uint32_t scePowerCancelRequest(void);
int scePowerGetBatteryLifePercent(void);
uint32_t scePowerGetGpuXbarClockFrequency(void);
int scePowerIsBatteryExist(void);
int scePowerRequestColdReset(void);
int scePowerRequestStandby(void);
int scePowerSetArmClockFrequency(int frequency);
int scePowerSetBusClockFrequency(int frequency);
int scePowerSetGpuXbarClockFrequency(int frequency);

uint32_t scePowerGetResumeCount(void);	/* vitasdk: kscePowerGetResumeCount */
int scePowerRequestResume(void);
int ScePowerForDriver_0D56C601(void);
int ScePowerForDriver_0D80B917(SceUID pid);
int scePowerSetSysClockFrequency(int frequency);	/* vitasdk: kscePowerSetSysClockFrequency */
uint32_t scePowerGetVipClockFrequency(void);	/* vitasdk: kscePowerGetVipClockFrequency */
uint32_t scePowerGetPowerSwMode(void);	/* vitasdk: kscePowerGetPowerSwMode */
int scePowerBatteryForbidCharging(void);	/* vitasdk: kscePowerBatteryForbidCharging */
/* vitasdk: kscePowerSetBusClockFrequencyProc */
int scePowerSetBusClockFrequencyProc(SceUID pid, int frequency);
int scePowerWlanDeactivate(void);	/* vitasdk: kscePowerWlanDeactivate */
int scePowerGetBusClockFrequencyProc(SceUID pid);	/* vitasdk: kscePowerGetBusClockFrequencyProc */
int scePowerGetUsingWlanProc(SceUID pid);
int scePowerRequestSuspendTouchAndGo(void);	/* vitasdk: kscePowerRequestSoftReset */
int scePowerGetWlanActivity(void);
int scePowerGetArmClockFrequencyProc(SceUID pid);	/* vitasdk: kscePowerGetArmClockFrequencyProc */
int ScePowerForDriver_38415146(uint32_t value);
int scePowerEncodeUBattery(void);	/* vitasdk: kscePowerEncodeUBattery */
int ScePowerForDriver_4159E0D9(SceUID pid);
int scePowerSetDisplayBrightness(uint32_t brightness);	/* vitasdk: kscePowerSetDisplayBrightness */
int scePowerSetUsingWlanProc(SceUID pid, uint32_t enabled);
int ScePowerForDriver_5210A6FE(SceUID pid);
int ScePowerForDriver_627A89C6(void);
int scePowerGetGpuXbarClockFrequencyProc(SceUID pid);	/* vitasdk: kscePowerGetGpuXbarClockFrequencyProc */
int ScePowerForDriver_660D5AB4(uint32_t timerId);
int ScePowerForDriver_661D670D(SceUID pid, uint32_t enabled);
uint32_t scePowerGetCameraBusClockFrequency(void);
int scePowerWlanActivate(void);	/* vitasdk: kscePowerWlanActivate */
int scePowerSetDisplayMaxBrightness(uint32_t limit);	/* vitasdk: kscePowerSetDisplayMaxBrightness */
/* vitasdk: kscePowerSetArmClockFrequencyProc */
int scePowerSetArmClockFrequencyProc(SceUID pid, int frequency);
/* vitasdk: kscePowerSetGpuXbarClockFrequencyProc */
int scePowerSetGpuXbarClockFrequencyProc(SceUID pid, int frequency);
int ScePowerForDriver_991BDEAF(uint32_t timerId, uint32_t mask);
int ScePowerForDriver_A6FF5997(uint32_t state);	/* vitasdk: kscePowerSetCallbackState */
int scePowerSetDmac5ClockFrequency(int frequency);	/* vitasdk: kscePowerSetDmac5ClockFrequency */
int ScePowerForDriver_C62B6164(void (*callback)(uint32_t, void *), uint32_t threshold, void *argument);
uint32_t scePowerGetSysClockFrequency(void);	/* vitasdk: kscePowerGetSysClockFrequency */
int ScePowerForDriver_C715F4F0(SceUID pid);
uint32_t scePowerGetCompatClockFrequency(void);
int ScePowerForDriver_D516D446(uint32_t *state);
int scePowerBatteryPermitCharging(void);	/* vitasdk: kscePowerBatteryPermitCharging */
/* vitasdk: kscePowerGetIdleTimer */
int scePowerGetIdleTimer(uint32_t timerId, uint64_t *elapsedOut, uint64_t *remainingOut);
uint32_t scePowerGetDmac5ClockFrequency(void);	/* vitasdk: kscePowerGetDmac5ClockFrequency */
int scePowerSetIdleTimerCountProc(SceUID pid, uint32_t unused, uint64_t interval);
int scePowerBatteryUpdateInfo(void);
int scePowerGetBatteryChargingStatus(void);
int scePowerGetBatteryCycleCount(void);
int scePowerGetBatteryElec(uint32_t *current);
int scePowerGetBatteryFullCapacity(void);
int scePowerGetBatteryLifeTime(void);
int scePowerGetBatteryRemainCapacity(void);
int scePowerGetBatteryRemainLevel(void);
int scePowerGetBatteryRemainMaxLevel(void);
int scePowerGetBatterySOH(void);
int scePowerGetBatteryTemp(void);
int scePowerGetBatteryVolt(void);
int scePowerGetCaseTemp(void);
int scePowerGetGpuClockFrequency(void);
int scePowerGetUsingWireless(void);
int scePowerIsBatteryCharging(void);
int scePowerIsLowBattery(void);
int scePowerIsLowBatteryInhibitUpdateDownload(void);
int scePowerIsLowBatteryInhibitUpdateReboot(void);
int scePowerIsRequest(void);
int scePowerIsSuspendRequired(void);
int scePowerRequestDisplayOff(void);
int scePowerRequestDisplayOn(void);
int scePowerRequestSuspend(void);
int scePowerSetGpuClockFrequency(int frequency);
int scePowerSetIdleTimerCount(uint64_t interval);
int scePowerUnregisterCallback(SceUID callback);

uint32_t scePowerGetArmClockFrequency(void);
uint32_t scePowerGetBusClockFrequency(void);

#ifdef __cplusplus
}
#endif
