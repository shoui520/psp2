/*
 * SceUdcd: driver registration, start and stop. Sony's file name is unknown;
 * one file per address range.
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

/* Original name unknown. Start a registered driver and move it to the bus. */
static inline __attribute__((always_inline)) int udcdStartDriverImpl(
	const char *name, unsigned int args, void *argp, int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	SceUdcdDriver *driver, *previous, *tail;
	unsigned int driverState;
	int result;

	if (!name || strnlen(name, 64) == 64)
		return SCE_UDCD_ERROR_USBDRIVER_INVALID_NAME;
	if (sceKernelIsIntrContext())
		return SCE_KERNEL_ERROR_ILLEGAL_CONTEXT;
	driverState = state->controllerDriverState;
	if (driverState == UDCD_CONTROLLER_DRIVER_ABSENT)
		return SCE_UDCD_ERROR_ALREADY_DONE;
	if (!strncmp(name, "USBDeviceControllerDriver", 64)) {
		if (driverState == UDCD_CONTROLLER_DRIVER_STARTED)
			return SCE_UDCD_ERROR_INVALID_ARGUMENT;
		result = state->startController(args, argp);
		if (result < 0)
			return result;
		state->controllerDriverState = UDCD_CONTROLLER_DRIVER_STARTED;
		return 0;
	}
	if (driverState == UDCD_CONTROLLER_DRIVER_STOPPED)
		return SCE_UDCD_ERROR_BUS_DRIVER_NOT_STARTED;
	if (state->controllerState == UDCD_CONTROLLER_STARTED)
		return SCE_UDCD_ERROR_DRIVER_IN_PROGRESS;
	previous = NULL;
	for (driver = udcdRegisteredDrivers[bus]; driver; driver = driver->link) {
		if (!strncmp(name, driver->driverName, 64))
			break;
		previous = driver;
	}
	if (!driver) {
		for (driver = state->drivers; driver; driver = driver->link) {
			if (!strncmp(name, driver->driverName, 64))
				return SCE_UDCD_ERROR_INVALID_ARGUMENT;
		}
		return UDCD_ERROR_DRIVER_NOT_REGISTERED;
	}
	result = driver->start(args, argp, driver->user_data);
	if (result < 0)
		return result;
	result = udcdValidateDriverDescriptors(driver);
	if (result < 0) {
		driver->stop(0, NULL, driver->user_data);
		return result;
	}
	if (previous)
		previous->link = driver->link;
	else
		udcdRegisteredDrivers[bus] = driver->link;
	tail = state->drivers;
	if (!tail) {
		driver->link = NULL;
		state->drivers = driver;
	} else {
		while (tail->link)
			tail = tail->link;
		tail->link = driver;
		driver->link = NULL;
	}
	if (driver->interface->expectNumber < 0)
		driver->interface->expectNumber = -1;
	state->interfaceCount += driver->interface->numInterfaces;
	state->endpointCount += driver->numEndpoints - 1;
	return 0;
}

__attribute__((noinline)) int udcdStartDriver(const char *name, unsigned int args, void *argp, int bus)
{
	return udcdStartDriverImpl(name, args, argp, bus);
}

int sceUdcdStart(const char *name, int args, void *argp)
{
	if (!udcdIsDriverBus(2))
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	if (!udcdGetActivationEnabled(2))
		return SCE_UDCD_ERROR_DRIVER_IN_PROGRESS;
	return udcdStartDriverImpl(name, args, argp, 2);
}

int SceUdcdForDriver_90F8BCAE(const char *name, int args, void *argp, int bus)
{
	if (!udcdIsDriverBus(bus))
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	if (!udcdGetActivationEnabled(bus))
		return SCE_UDCD_ERROR_DRIVER_IN_PROGRESS;
	return udcdStartDriverImpl(name, args, argp, bus);
}

/* Original name unknown. Stop a bus driver and return it to the registry. */
static inline __attribute__((always_inline)) int udcdStopDriverImpl(
	const char *name, unsigned int args, void *argp, int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	SceUdcdDriver *driver, *previous, *tail;
	unsigned int driverState;
	int result;

	if (!name || strnlen(name, 64) == 64)
		return SCE_UDCD_ERROR_USBDRIVER_INVALID_NAME;
	if (sceKernelIsIntrContext())
		return SCE_KERNEL_ERROR_ILLEGAL_CONTEXT;
	driverState = state->controllerDriverState;
	if (driverState == UDCD_CONTROLLER_DRIVER_ABSENT)
		return SCE_UDCD_ERROR_ALREADY_DONE;
	if (state->controllerState == UDCD_CONTROLLER_STARTED)
		return SCE_UDCD_ERROR_MEMORY_EXHAUSTED;
	if (!strncmp(name, "USBDeviceControllerDriver", 64)) {
		if (driverState == UDCD_CONTROLLER_DRIVER_STOPPED)
			return SCE_UDCD_ERROR_INVALID_ARGUMENT;
		if (state->drivers)
			return SCE_UDCD_ERROR_DRIVER_IN_PROGRESS;
		result = state->stopController(args, argp);
		if (result < 0)
			return result;
		state->controllerDriverState = UDCD_CONTROLLER_DRIVER_STOPPED;
		return 0;
	}
	if (driverState == UDCD_CONTROLLER_DRIVER_STOPPED)
		return SCE_UDCD_ERROR_BUS_DRIVER_NOT_STARTED;
	previous = NULL;
	for (driver = state->drivers; driver; driver = driver->link) {
		if (!strncmp(name, driver->driverName, 64))
			break;
		previous = driver;
	}
	if (!driver) {
		for (driver = udcdRegisteredDrivers[bus]; driver; driver = driver->link) {
			if (!strncmp(name, driver->driverName, 64))
				return SCE_UDCD_ERROR_INVALID_ARGUMENT;
		}
		return UDCD_ERROR_DRIVER_NOT_REGISTERED;
	}
	result = driver->stop(args, argp, driver->user_data);
	if (result < 0)
		return result;
	if (previous)
		previous->link = driver->link;
	else
		state->drivers = driver->link;
	tail = udcdRegisteredDrivers[bus];
	if (!tail) {
		driver->link = NULL;
		udcdRegisteredDrivers[bus] = driver;
	} else {
		while (tail->link)
			tail = tail->link;
		tail->link = driver;
		driver->link = NULL;
	}
	state->endpointCount += 1 - driver->numEndpoints;
	state->interfaceCount -= driver->interface->numInterfaces;
	if (bus == 2 && !strncmp(name, "USB_MTP_Driver", 64) &&
	    sceKernelIsUserModeThread())
		state->mtpProcess = sceKernelGetProcessId();
	return 0;
}

__attribute__((noinline)) int udcdStopDriver(const char *name, unsigned int args, void *argp, int bus)
{
	return udcdStopDriverImpl(name, args, argp, bus);
}

int sceUdcdStop(const char *name, int args, void *argp)
{
	if (!udcdIsDriverBus(2))
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	if (!udcdGetActivationEnabled(2))
		return SCE_UDCD_ERROR_DRIVER_IN_PROGRESS;
	return udcdStopDriverImpl(name, args, argp, 2);
}

int SceUdcdForDriver_150FD3BB(const char *name, int args, void *argp, int bus)
{
	if (!udcdIsDriverBus(bus))
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	if (!udcdGetActivationEnabled(bus))
		return SCE_UDCD_ERROR_DRIVER_IN_PROGRESS;
	return udcdStopDriverImpl(name, args, argp, bus);
}

int SceUdcdForDriver_0F3595AE(int bus)
{
	struct udcdBusState *state;
	int result;

	if (!udcdIsDriverBus(bus))
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	result = udcdDeactivateBus(bus);
	if (result < 0 && result != (int)SCE_UDCD_ERROR_INVALID_ARGUMENT)
		return result;
	state = &udcdBuses[bus];
	while (state->drivers) {
		result = udcdStopDriverImpl(state->drivers->driverName, 0, NULL, bus);
		if (result < 0 && result != (int)SCE_UDCD_ERROR_INVALID_ARGUMENT)
			return result;
	}
	result = udcdStopDriver("USBDeviceControllerDriver", 0, NULL, bus);
	return result >= 0 || result == (int)SCE_UDCD_ERROR_INVALID_ARGUMENT ? 0 : result;
}

int SceUdcdForDriver_360E95B9(int unused, int bus)
{
	SceUdcdDriver *driver;
	int result;

	(void)unused;
	if (!udcdIsDriverBus(bus))
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	result = udcdStartDriver("USBDeviceControllerDriver", 0, NULL, bus);
	if (result < 0)
		return result;
	while (udcdRegisteredDrivers[bus]) {
		result = udcdStartDriverImpl(
			udcdRegisteredDrivers[bus]->driverName, 0, NULL, bus);
		if (result < 0)
			goto stop_controller;
	}
	result = udcdActivateBus(0x4e4, 0, bus);
	if (result >= 0)
		return 0;
	for (driver = udcdRegisteredDrivers[bus]; driver; driver = driver->link) {
		const char *name = driver->driverName;

		if (udcdIsDriverBus(bus) && udcdGetActivationEnabled(bus))
			udcdStopDriver(name, 0, NULL, bus);
	}
stop_controller:
	if (udcdIsDriverBus(bus) && udcdGetActivationEnabled(bus))
		udcdStopDriver("USBDeviceControllerDriver", 0, NULL, bus);
	return result;
}

int SceUdcdForDriver_64675918(SceUdcdDriver *driver, int bus)
{
	SceUdcdDriver *head, *current;
	const char *name;
	int interfaces;

	if (!udcdIsDriverBus(bus))
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	if (!driver)
		return SCE_UDCD_ERROR_USBDRIVER_INVALID_DRIVER;
	name = driver->driverName;
	if (!name || strnlen(name, 0x40) == 0x40)
		return SCE_UDCD_ERROR_USBDRIVER_INVALID_NAME;
	if (!driver->start || !driver->stop)
		return SCE_UDCD_ERROR_USBDRIVER_INVALID_FUNCS;
	interfaces = driver->interface->numInterfaces;
	if (driver->interface->expectNumber >= 0)
		interfaces += driver->interface->expectNumber;
	if (interfaces > 8)
		return UDCD_ERROR_TOO_MANY_INTERFACES;
	head = udcdRegisteredDrivers[bus];
	if (!head) {
		driver->bus = bus;
		driver->link = NULL;
		udcdRegisteredDrivers[bus] = driver;
		return 0;
	}
	current = head;
	do {
		if (!strncmp(name, current->driverName, 0x40))
			return SCE_UDCD_ERROR_INVALID_ARGUMENT;
		current = current->link;
	} while (current);
	for (current = head; current->link; current = current->link)
		;
	current->link = driver;
	/* Sony sets bus only when inserting into an empty registered list. */
	driver->link = NULL;
	return 0;
}

int sceUdcdRegister(SceUdcdDriver *driver)
{
	return SceUdcdForDriver_64675918(driver, 2);
}

int SceUdcdForDriver_6CCD152E(SceUdcdDriver *driver, int bus)
{
	SceUdcdDriver *current, *previous = NULL;
	const char *name;

	if (!udcdIsDriverBus(bus))
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	if (!driver)
		return SCE_UDCD_ERROR_USBDRIVER_INVALID_DRIVER;
	name = driver->driverName;
	if (!name || strnlen(name, 0x40) == 0x40)
		return SCE_UDCD_ERROR_USBDRIVER_INVALID_NAME;
	if (udcdBuses[bus].controllerState == UDCD_CONTROLLER_STARTED)
		return SCE_UDCD_ERROR_MEMORY_EXHAUSTED;
	for (current = udcdRegisteredDrivers[bus]; current;
	     previous = current, current = current->link) {
		if (strncmp(name, current->driverName, 0x40))
			continue;
		if (previous)
			previous->link = current->link;
		else
			udcdRegisteredDrivers[bus] = current->link;
		return 0;
	}
	for (current = udcdBuses[bus].drivers; current; current = current->link)
		if (!strncmp(name, current->driverName, 0x40))
			return SCE_UDCD_ERROR_DRIVER_IN_PROGRESS;
	return UDCD_ERROR_DRIVER_NOT_REGISTERED;
}

int sceUdcdUnregister(SceUdcdDriver *driver)
{
	return SceUdcdForDriver_6CCD152E(driver, 2);
}

static inline __attribute__((always_inline)) int udcdGetDriverState(
	const char *name, int bus)
{
	SceUdcdDriver *driver;

	if (!udcdIsDriverBus(bus))
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	if (!name || strnlen(name, 0x40) == 0x40)
		return SCE_UDCD_ERROR_USBDRIVER_INVALID_NAME;
	for (driver = udcdRegisteredDrivers[bus]; driver; driver = driver->link)
		if (!strncmp(name, driver->driverName, 0x40))
			return 1;
	for (driver = udcdBuses[bus].drivers; driver; driver = driver->link)
		if (!strncmp(name, driver->driverName, 0x40))
			return 2;
	return -1;
}

int SceUdcdForDriver_C0CA5DDB(const char *name)
{
	return udcdGetDriverState(name, 2);
}

int SceUdcdForDriver_512F77BC(const char *name, int bus)
{
	return udcdGetDriverState(name, bus);
}
