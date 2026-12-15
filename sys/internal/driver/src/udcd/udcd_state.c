/*
 * SceUdcd: bus state events, waits and device information. Sony's file name
 * is unknown; one file per address range.
 */
#include "udcd_internal.h"
#include <string.h>
#include <kernel/sysmem/sysclib.h>
#include <kernel/modulemgr_driver.h>
#include <kernel/sysmem/procevent.h>
#include <kernel/threadmgr_driver.h>
#include <kernel/intrmgr.h>
#include <kernel/sysmem/sysmem.h>
#include <kernel/error.h>
#include <kernel/sysmem/suspend.h>
#include <driver/udcd.h>

/* Original name unknown. Poll the PHY with the native bounded busy delay. */
int udcdPollBusInitialized(unsigned int delay, int bus)
{
	volatile ScePervasive2Registers *registers;
	volatile unsigned int remaining;
	unsigned int mask;
	int attempts;

	if (bus < 0 || bus > 2)
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	registers = udcdPervasive2Registers;
	mask = 1u << bus;
	for (attempts = 10; attempts; attempts--) {
		remaining = delay * 45;
		while (remaining)
			remaining--;
		if (registers->usbPhyReady & mask)
			break;
	}
	return (registers->usbPhyReady >> bus) & 1 ? 0 : UDCD_ERROR_TIMEOUT;
}

int SceUdcdForDriver_1C684884(unsigned int timeout, int bus)
{
	struct udcdBusState *state;
	SceKernelIntrStatus status;
	int result;

	if (bus < 0 || bus > 2)
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	state = &udcdBuses[bus];
	status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
	if (udcdPervasive2Registers->usbPhyReady & (1u << bus)) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, status);
		return 0;
	}
	sceKernelClearEventFlag(state->phyReadyEvent, ~1u);
	sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, status);
	result = sceKernelWaitEventFlag(state->phyReadyEvent, 1, SCE_KERNEL_EVF_WAITMODE_OR, NULL,
				       timeout ? &timeout : NULL);
	return result == SCE_KERNEL_ERROR_WAIT_TIMEOUT ? UDCD_ERROR_TIMEOUT : result;
}

int SceUdcdForDriver_7AD0C8D1(SceUdcdWaitParam *parameter, unsigned int timeout,
			    int bus)
{
	struct udcdBusState *state;
	unsigned int bits = 0, pattern;
	unsigned int *remaining;
	int result;

	if (!udcdIsDriverBus(bus))
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	state = &udcdBuses[bus];
	if (!parameter || ((unsigned int)parameter->controller & ~0x3000u) ||
	    ((unsigned int)parameter->status & ~0x700u) ||
	    ((unsigned int)parameter->cable & ~0x30u) ||
	    ((unsigned int)parameter->connection & ~0xfu))
		return UDCD_ERROR_INVALID_ARGUMENT;
	remaining = timeout ? &timeout : NULL;
	for (;;) {
		if (parameter->driverName) {
			while (SceUdcdForDriver_512F77BC(parameter->driverName, bus) != 2) {
				result = sceKernelWaitEventFlag(state->stateEvent, 0x80004000,
							       SCE_KERNEL_EVF_WAITMODE_OR |
							       SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT,
							       &bits, remaining);
				if (state->waitError)
					return state->waitError;
				if (result == SCE_KERNEL_ERROR_WAIT_TIMEOUT)
					return UDCD_ERROR_TIMEOUT;
				if (result < 0)
					return UDCD_ERROR_INTERRUPTED;
			}
		}
		pattern = parameter->controller | parameter->status | parameter->cable |
			  parameter->connection;
		if (!pattern)
			return 0;
		result = sceKernelWaitEventFlag(state->stateEvent, pattern | 0x80004000,
					       SCE_KERNEL_EVF_WAITMODE_OR, &bits, remaining);
		if (state->waitError)
			return state->waitError;
		if (result < 0) {
			if (result == SCE_KERNEL_ERROR_WAIT_TIMEOUT)
				return UDCD_ERROR_TIMEOUT;
			if (result == SCE_KERNEL_ERROR_WAIT_CANCEL ||
			    result == SCE_KERNEL_ERROR_THREAD_SUSPENDED ||
			    result == SCE_KERNEL_ERROR_THREAD_STOPPED)
				return UDCD_ERROR_INTERRUPTED;
			return result;
		}
		if (!(bits & 0x4000))
			return 0;
	}
}

int sceUdcdWaitState(SceUdcdWaitParam *parameter, unsigned int timeout)
{
	return SceUdcdForDriver_7AD0C8D1(parameter, timeout, 2);
}

/* Original name unknown. Keep USB activity awake while its alarm is enabled. */
SceUInt32 udcdAlarmTick(void *argp)
{
	int bus = (int)(uintptr_t)argp;
	struct udcdBusState *state;
	unsigned int powerStatus;

	if (!bus)
		return UDCD_ERROR_INVALID_ARGUMENT;
	if (!udcdIsDriverBus(bus))
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	state = &udcdBuses[bus];
	state->alarmTickTimer = -1;
	ScePowerForDriver_8C0D2051(&powerStatus);
	if (state->connectionState == SCE_UDCD_STATUS_CONNECTION_ESTABLISHED && state->busPowered == 1 && state->chargingEnabled == 1 &&
	    (powerStatus & 0xf00) != 0x200) {
		sceKernelPowerTick(1);
		state->alarmTickTimer = SceThreadmgrForDriver_C58DF384("SceUdcdAlarmTickTimer",
			5000000, udcdAlarmTick, argp);
	}
	return 0;
}

/* Original name unknown. Publish state and update its timer/callback policy. */
static inline __attribute__((always_inline)) void udcdPublishState(int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	unsigned int pattern, activation, changed;
	int configured;

	sceKernelClearEventFlag(state->stateEvent, 0);
	pattern = state->controllerState | state->activationState | state->cableState | state->connectionState;
	if (state->waitError)
		pattern |= UDCD_STATE_ERROR;
	sceKernelSetEventFlag(state->stateEvent, pattern);
	if (bus == 2 && state->busPowered == 1 && state->chargingEnabled == 1) {
		configured = state->connectionState == SCE_UDCD_STATUS_CONNECTION_ESTABLISHED;
		if (state->alarmTickTimer > 0) {
			sceKernelCancelAlarm(state->alarmTickTimer);
			state->alarmTickTimer = -1;
		}
		if (configured)
			state->alarmTickTimer = SceThreadmgrForDriver_C58DF384("SceUdcdAlarmTickTimer",
				0, udcdAlarmTick, (void *)(uintptr_t)2);
	}
	activation = state->activationState;
	if (state->callbackThread != -1) {
		changed = activation & ~state->notifiedMask;
		if ((changed & state->callbackMask) &&
		    sceKernelSetEventWithNotifyCallback(state->callbackEvent, 0x1000000, 0, changed) >= 0)
			state->notifiedMask = changed;
	}
}

void udcdUpdateStateEvent(int bus)
{
	udcdPublishState(bus);
}

int SceUdcdForDriver_EBB1E86B(void)
{
	int waiters;

	if (!udcdIsDriverBus(2))
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	sceKernelCancelEventFlag(udcdBuses[2].stateEvent, 0, &waiters);
	udcdPublishState(2);
	return 0;
}

int SceUdcdForDriver_DB7EF7AB(int bus)
{
	int waiters;

	if (!udcdIsDriverBus(bus))
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	sceKernelCancelEventFlag(udcdBuses[bus].stateEvent, 0, &waiters);
	udcdPublishState(bus);
	return 0;
}

int sceUdcdGetDeviceState(void)
{
	struct udcdBusState *state = &udcdBuses[2];

	if (!udcdIsDriverBus(2))
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	return state->activationState | state->controllerState | state->cableState | state->connectionState;
}

int SceUdcdForDriver_409DD196(int bus)
{
	struct udcdBusState *state;

	if (!udcdIsDriverBus(bus))
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	state = &udcdBuses[bus];
	return state->activationState | state->controllerState | state->cableState | state->connectionState;
}

int SceUdcdForDriver_78BF2A28(const SceUdcdDeviceInfo *information)
{
	if (!udcdIsDriverBus(2))
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	udcdBuses[2].pendingEventDetail = information->eventDetail;
	return 0;
}

int SceUdcdForDriver_E4F32EDA(const SceUdcdDeviceInfo *information, int bus)
{
	if (!udcdIsDriverBus(bus))
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	udcdBuses[bus].pendingEventDetail = information->eventDetail;
	return 0;
}

void SceUdcdForDriver_B1454F11(const unsigned int *value)
{
	if (value)
		udcdBuses[2].driverSetting = *value;
}

int sceUdcdGetDeviceInfo(SceUdcdDeviceInfo *information)
{
	if (!udcdIsDriverBus(2))
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	information->lastEvent = udcdBuses[2].deviceInformation.lastEvent;
	information->eventDetail = udcdBuses[2].deviceInformation.eventDetail;
	return 0;
}

int SceUdcdForDriver_45EB0177(SceUdcdDeviceInfo *information, int bus)
{
	if (!udcdIsDriverBus(bus))
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	information->lastEvent = udcdBuses[bus].deviceInformation.lastEvent;
	information->eventDetail = udcdBuses[bus].deviceInformation.eventDetail;
	return 0;
}

/* Original name unknown. Refresh advertised bus power and battery charging. */
static inline __attribute__((always_inline)) void udcdApplyUsbCharging(int bus)
{
	struct udcdBusState *state = &udcdBuses[2];
	unsigned char attributes, maxPower;
	int enabled;

	if (bus != 2)
		return;
	if (state->controllerState != UDCD_CONTROLLER_STARTED) {
		enabled = state->chargingEnabled == 1;
	} else {
		enabled = state->busPowered == 1 && state->chargingEnabled == 1;
		if (state->cableState != SCE_UDCD_STATUS_CABLE_CONNECTED) {
			attributes = enabled ? 0x80 : 0xc0;
			maxPower = enabled ? 0xfa : 1;
			state->fullSpeedConfiguration->configDescriptors->bmAttributes = attributes;
			state->fullSpeedConfiguration->configDescriptors->bMaxPower = maxPower;
			udcdMakeDeviceQualifier(state->fullSpeedDevice, state->fullSpeedQualifier);
			if (udcdSerializeConfiguration(state->fullSpeedConfiguration->configDescriptors,
						       state->fullSpeedDescriptorData) < 0)
				return;
			if (state->highSpeedConfiguration) {
				state->highSpeedConfiguration->configDescriptors->bmAttributes = attributes;
				state->highSpeedConfiguration->configDescriptors->bMaxPower = maxPower;
				udcdMakeDeviceQualifier(state->highSpeedDevice, state->highSpeedQualifier);
				if (udcdSerializeConfiguration(
					state->highSpeedConfiguration->configDescriptors,
					state->highSpeedDescriptorData) < 0)
					return;
			}
			sceKernelDcacheCleanRange(state->fullSpeedDescriptorData, 0x1000);
		}
	}
	if (enabled)
		scePowerBatteryEnableUsbCharging();
	else
		scePowerBatteryDisableUsbCharging();
	scePowerSetWakeupCondition(0x8000, enabled);
}

void udcdUpdateUsbCharging(int bus)
{
	udcdApplyUsbCharging(bus);
}

/* Original name unknown. Wake waiters without retaining the transition bit. */
void udcdNotifyStateChange(int bus)
{
	sceKernelSetEventFlag(udcdBuses[bus].stateEvent, 0x4000);
	sceKernelClearEventFlag(udcdBuses[bus].stateEvent, ~0x4000U);
}

/* Native restart policy is inlined into both reactivation entry points. */
static inline __attribute__((always_inline)) void udcdReactivateBus(void)
{
	struct udcdBusState *state = &udcdBuses[2];
	unsigned int policy, information;
	unsigned short productId;

	udcdSetActivationEnabled(0, 2);
	policy = state->busPowered;
	information = state->pendingEventDetail;
	productId = state->fullSpeedDevice->idProduct;
	udcdDeactivateBus(2);
	udcdActivateBus(productId, policy, 2);
	state->pendingEventDetail = information;
	udcdSetActivationEnabled(1, 2);
}

int SceUdcdForDriver_28BFEC45(void)
{
	udcdReactivateBus();
	return 0;
}

int SceUdcdForDriver_2D91F8C3(unsigned int enabled)
{
	struct udcdBusState *state = &udcdBuses[2];

	state->chargingEnabled = enabled;
	if (state->controllerState == UDCD_CONTROLLER_STARTED && state->cableState == SCE_UDCD_STATUS_CABLE_CONNECTED && state->activationState != SCE_UDCD_STATUS_IS_CHARGING)
		udcdReactivateBus();
	else
		udcdApplyUsbCharging(2);
	return 0;
}
