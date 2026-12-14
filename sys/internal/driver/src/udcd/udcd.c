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

struct udcdBusState udcdBuses[3] = { { 0 } };
struct udcdControllerOperations udcdOperations[3] = { { 0 } };
struct udcdControllerState udcdControllers[3] = { { 0 } };
volatile ScePervasive2Registers *volatile udcdPervasive2Registers = NULL;
SceUID udcdPhyRegisterBlock = 0;
#if FW_IS_400
int udcdProcessEventResult = 0;
SceUdcdStringDescriptor udcdLanguageDescriptors[3] = { { 0 } };
unsigned char udcdControlResponse[2] = { 0 };
#else
SceUdcdStringDescriptor udcdLanguageDescriptors[3] = { { 0 } };
unsigned char udcdControlResponse[2] = { 0 };
int udcdProcessEventResult = 0;
#endif
SceUdcdDriver *udcdRegisteredDrivers[3] = { 0 };

/* Original names unknown. Initialize the registered bus callbacks. */
int udcdInitializeBusTwo(int args, void *argp)
{
	struct udcdBusState *state = &udcdBuses[2];
	SceKernelIntrStatus status;

	status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
	state->suspendState = -1;
	state->cableState = SCE_UDCD_STATUS_CABLE_DISCONNECTED;
	state->stringDescriptorCount = 0;
	state->endpointCount = 1;
	state->connectionState = SCE_UDCD_STATUS_CONNECTION_NEW;
	state->controllerState = UDCD_CONTROLLER_STOPPED;
	state->resumeControllerState = UDCD_CONTROLLER_STOPPED;
	state->interfaceCount = 0;
	state->drivers = NULL;
	state->languageDescriptor = NULL;
	udcdUpdateStateEvent(2);
	state->endpoints[0].direction = 0xff;
	state->requestBlocked = 0;
	state->endpoints[0].type = 0;
	state->endpoints[0].requestTail = NULL;
	state->endpoints[0].requestHead = NULL;
	state->endpoints[0].endpoint = &state->controlEndpoint;
	state->controlEndpoint.transmittedBytes = 0;
	state->controlEndpoint.driverEndpointNumber = 0;
	state->controlEndpoint.endpointNumber = 0;
	UDCD_OPERATION(2, initializeQueues)(2);
	sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, status);
	return 0;
}

int udcdInitializeBusOne(int args, void *argp)
{
	struct udcdBusState *state = &udcdBuses[1];
	SceKernelIntrStatus status;

	status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
	state->suspendState = -1;
	state->cableState = SCE_UDCD_STATUS_CABLE_DISCONNECTED;
	state->controllerState = UDCD_CONTROLLER_STOPPED;
	state->resumeControllerState = UDCD_CONTROLLER_STOPPED;
	state->interfaceCount = 0;
	state->drivers = NULL;
	state->languageDescriptor = NULL;
	state->stringDescriptorCount = 0;
	state->endpointCount = 1;
	state->connectionState = SCE_UDCD_STATUS_CONNECTION_NEW;
	udcdUpdateStateEvent(1);
	state->endpoints[0].endpoint = &state->controlEndpoint;
	state->endpoints[0].direction = 0xff;
	state->requestBlocked = 0;
	state->controlEndpoint.endpointNumber = 0;
	state->controlEndpoint.driverEndpointNumber = 0;
	state->controlEndpoint.transmittedBytes = 0;
	state->endpoints[0].type = 0;
	state->endpoints[0].requestTail = NULL;
	state->endpoints[0].requestHead = NULL;
	UDCD_OPERATION(1, initializeQueues)(1);
	sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, status);
	return 0;
}

/* Original name unknown. Map each driver's endpoint aliases to hardware slots. */
int udcdAssignEndpointNumbers(int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	SceUdcdDriver *driver;
	SceUdcdEndpoint *endpoint, *candidate;
	int occupied[8];
	int direction[8];
	int index, alias, number;

	for (number = 0; number < 8; number++)
		occupied[number] = -1;
	for (number = 1; number < 8; number++)
		direction[number] = number & 1 ? 0x80 : 0;

	for (driver = state->drivers; driver; driver = driver->link) {
		driver->endpoints[0].endpointNumber = 0;
		for (index = 1; index < driver->numEndpoints; index++) {
			endpoint = &driver->endpoints[index];
			for (alias = 1; alias < driver->numEndpoints; alias++) {
				candidate = &driver->endpoints[alias];
				if (candidate->driverEndpointNumber != endpoint->driverEndpointNumber ||
				    occupied[candidate->endpointNumber] == -1)
					continue;
				if (endpoint->direction != candidate->direction)
					return UDCD_ERROR_ENDPOINT_MISMATCH;
				endpoint->endpointNumber = candidate->endpointNumber;
				break;
			}
			if (endpoint->endpointNumber)
				continue;
			for (number = 1; number < 8; number++) {
				if (occupied[number] == -1 && endpoint->direction == direction[number]) {
					endpoint->endpointNumber = number;
					occupied[number] = number;
					state->endpoints[endpoint->endpointNumber].endpoint = endpoint;
					break;
				}
			}
			if (endpoint->endpointNumber == 0)
				return UDCD_ERROR_NO_ENDPOINT;
		}
	}
	return 0;
}

/* Original name unknown. A process dies: drop its state callback. */
int udcdProcessKill(SceUID pid, ProcEventParam *param, void *common)
{
	udcdUnregisterCallback(pid, 0);
	return 0;
}

/* At most eight drivers; the per-driver count arrays keep their totals in the last slot. */
#define UDCD_DRIVER_MAX 8

/* Original name unknown. Build the combined full/high-speed configuration. */
SceUdcdConfiguration *udcdBuildConfiguration(int speed, const int *stringCounts,
					    int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	struct udcdConfigurationAllocation *allocation;
	SceKernelAllocMemBlockKernelOpt options;
	SceUdcdConfiguration *source;
	SceUdcdDriver *driver;
	SceUdcdInterfaceSettings *settings, *driverSettings;
	SceUdcdInterfaceDescriptor *interface, *sourceInterface;
	SceUdcdEndpointDescriptor *endpoint, *sourceEndpoint;
	SceUdcdEndpoint *driverEndpoint;
	unsigned char *extra;
	unsigned int required, wireLength = 0;
	int interfaceCounts[UDCD_DRIVER_MAX + 1], descriptorCounts[UDCD_DRIVER_MAX + 1];
	int endpointCounts[UDCD_DRIVER_MAX + 1], drivers = 0;
	int index, settingIndex, descriptorIndex, endpointIndex, alias;
	int interfaceOffset = 0, stringOffset, number, direction;
	SceUID *memBlock;

	interfaceCounts[UDCD_DRIVER_MAX] = 0;
	descriptorCounts[UDCD_DRIVER_MAX] = 0;
	endpointCounts[UDCD_DRIVER_MAX] = 0;
	for (driver = state->drivers; driver; driver = driver->link) {
		source = speed == 1 ? driver->configuration : driver->configuration_hi;
		interfaceCounts[drivers] = source->configDescriptors->bNumInterfaces;
		wireLength += source->configDescriptors->wTotalLength;
		descriptorCounts[drivers] = 0;
		for (index = 0; index < interfaceCounts[drivers]; index++)
			descriptorCounts[drivers] += source->settings[index].numDescriptors;
		endpointCounts[drivers] = driver->numEndpoints - 1;
		interfaceCounts[UDCD_DRIVER_MAX] += interfaceCounts[drivers];
		endpointCounts[UDCD_DRIVER_MAX] += endpointCounts[drivers];
		descriptorCounts[UDCD_DRIVER_MAX] += descriptorCounts[drivers];
		if (++drivers > UDCD_DRIVER_MAX)
			return NULL;
	}
	wireLength += (1 - drivers) * 9;
	required = endpointCounts[UDCD_DRIVER_MAX] * 9 + descriptorCounts[UDCD_DRIVER_MAX] * 15 + interfaceCounts[UDCD_DRIVER_MAX] * 12 + 0x47 + wireLength;
	memBlock = speed == 1 ? &state->fullSpeedConfigMemBlock :
				&state->highSpeedConfigMemBlock;
	if (required > 0x1000)
		return NULL;
	memset(&options, 0, sizeof(options));
	options.size = sizeof(options);
	options.attr = 0x200000;
	*memBlock = sceKernelAllocMemBlockForKernel("SceUdcdConfigDesc", SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_ROOT_RW, 0x1000, &options);
	if (*memBlock < 0 || sceKernelGetMemBlockBase(*memBlock, (void **)&allocation) < 0)
		return NULL;
	settings = (SceUdcdInterfaceSettings *)(allocation + 1);
	interface = (SceUdcdInterfaceDescriptor *)(settings + interfaceCounts[UDCD_DRIVER_MAX]);
	endpoint = (SceUdcdEndpointDescriptor *)(interface + descriptorCounts[UDCD_DRIVER_MAX] + 1);
	extra = endpointCounts[UDCD_DRIVER_MAX] ? (unsigned char *)(endpoint + endpointCounts[UDCD_DRIVER_MAX] + 1) :
			    (unsigned char *)endpoint;
	allocation->configuration.configDescriptors = &allocation->descriptor;
	allocation->configuration.settings = settings;
	allocation->configuration.interfaceDescriptors = interface;
	allocation->configuration.endpointDescriptors = endpointCounts[UDCD_DRIVER_MAX] ? endpoint : NULL;
	driver = state->drivers;
	source = speed == 1 ? driver->configuration : driver->configuration_hi;
	memcpy(&allocation->descriptor, source->configDescriptors, sizeof(allocation->descriptor));
	allocation->descriptor.bNumInterfaces = interfaceCounts[UDCD_DRIVER_MAX];
	allocation->descriptor.iConfiguration = 0;
	allocation->descriptor.wTotalLength = wireLength;
	if (state->busPowered == 1 && state->chargingEnabled == 1) {
		allocation->descriptor.bMaxPower = 0xfa;
		allocation->descriptor.bmAttributes = 0x80;
	} else {
		allocation->descriptor.bMaxPower = 1;
		allocation->descriptor.bmAttributes = 0xc0;
	}
	allocation->descriptor.settings = settings;
	stringOffset = state->stringDescriptorCount;
	for (index = 0; driver; driver = driver->link, index++) {
		source = speed == 1 ? driver->configuration : driver->configuration_hi;
		driverSettings = settings;
		memcpy(settings, source->settings, interfaceCounts[index] * sizeof(*settings));
		memcpy(interface, source->interfaceDescriptors,
		       descriptorCounts[index] * sizeof(*interface));
		if (endpointCounts[index])
			memcpy(endpoint, source->endpointDescriptors,
			       endpointCounts[index] * sizeof(*endpoint));
		for (settingIndex = 0; settingIndex < interfaceCounts[index]; settingIndex++, settings++) {
			settings->descriptors = interface;
			sourceInterface = source->settings[settingIndex].descriptors;
			if (!sourceInterface)
				return NULL;
			for (descriptorIndex = 0; descriptorIndex < (int)settings->numDescriptors;
			     descriptorIndex++, interface++, sourceInterface++) {
				interface->bInterfaceNumber += interfaceOffset;
				if (interface->iInterface)
					interface->iInterface += stringOffset;
				if (interface->extraLength) {
					interface->extra = extra;
					memcpy(extra, sourceInterface->extra, interface->extraLength);
					extra += interface->extraLength;
				}
				if (interface->bNumEndpoints)
					interface->endpoints = endpoint;
				sourceEndpoint = sourceInterface->endpoints;
				for (endpointIndex = 0; endpointIndex < interface->bNumEndpoints;
				     endpointIndex++, endpoint++, sourceEndpoint++) {
					number = endpoint->bEndpointAddress & 0xf;
					for (alias = 1; alias < driver->numEndpoints; alias++)
						if (driver->endpoints[alias].driverEndpointNumber == number)
							break;
					if (alias >= driver->numEndpoints)
						return NULL;
					driverEndpoint = &driver->endpoints[alias];
					direction = endpoint->bEndpointAddress & 0x80;
					if (driverEndpoint->direction == direction)
						number = driverEndpoint->endpointNumber;
					endpoint->bEndpointAddress = number | direction;
					if (endpoint->extraLength) {
						endpoint->extra = extra;
						memcpy(extra, sourceEndpoint->extra, endpoint->extraLength);
						extra += endpoint->extraLength;
					}
				}
			}
		}
		if (driver->configure)
			driver->configure(speed, stringOffset, driverSettings, driver->user_data);
		interfaceOffset += interfaceCounts[index];
		stringOffset += stringCounts[index];
	}
	interface->bLength = 0;
	if (endpointCounts[UDCD_DRIVER_MAX])
		endpoint->bLength = 0;
	return &allocation->configuration;
}

/* The native templates include a second, empty 64-byte string slot. */
struct udcdDefaultString {
	SceUdcdStringDescriptor descriptor;
	SceUdcdStringDescriptor reserved;
};

static const struct udcdDefaultString udcdManufacturerString = {
	.descriptor = { 10, 3, { 'S', 'O', 'N', 'Y' } },
};

static const struct udcdDefaultString udcdProductString = {
	.descriptor = { 20, 3, { '"', 'P', 'S', ' ', 'V', 'i', 't', 'a', '"' } },
};

/* Original name unknown. Compose the device and driver string descriptors. */
int udcdBuildDeviceDescriptors(unsigned short productId, int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	SceUdcdDriver *driver;
	SceUdcdDeviceDescriptor *descriptor, *device;
	SceUdcdStringDescriptor *product = NULL, *serial = NULL, *string, *cursor;
	SceKernelAllocMemBlockKernelOpt options;
	void *base;
	int usbVersion = 0;
	unsigned int packetSize = 0;
	int stringCounts[8], *count;
	int driverCount = 0, strings = 0, speeds = 2, descriptorBytes, index;

	for (driver = state->drivers; driver; driver = driver->link) {
		if (!driver->descriptor_hi || !driver->configuration_hi) {
			speeds = 1;
		} else {
			descriptor = driver->descriptor_hi;
			if (descriptor->bLength != 18)
				return UDCD_ERROR_INVALID_DEVICE_DESC;
			if (descriptor->bDescriptorType != 1)
				return UDCD_ERROR_INVALID_DEVICE_DESC;
			if (!descriptor->bNumConfigurations)
				return UDCD_ERROR_INVALID_DEVICE_DESC;
		}
		descriptor = driver->descriptor;
		if (descriptor->bLength != 18)
			return UDCD_ERROR_INVALID_DEVICE_DESC;
		if (descriptor->bDescriptorType != 1)
			return UDCD_ERROR_INVALID_DEVICE_DESC;
		if (!descriptor->bNumConfigurations ||
		    (descriptor->bMaxPacketSize0 != 8 && descriptor->bMaxPacketSize0 != 16 &&
		     descriptor->bMaxPacketSize0 != 32 && descriptor->bMaxPacketSize0 != 64))
			return UDCD_ERROR_INVALID_DEVICE_DESC;
		if (!driverCount) {
			usbVersion = descriptor->bcdUSB;
			packetSize = descriptor->bMaxPacketSize0;
		} else {
			if (packetSize >= descriptor->bMaxPacketSize0)
				packetSize = descriptor->bMaxPacketSize0;
			if (usbVersion >= descriptor->bcdUSB)
				usbVersion = descriptor->bcdUSB;
		}
		if (driver->stringDescriptorProduct && !product && descriptor->iProduct == 2)
			product = driver->stringDescriptorProduct;
		if (driver->stringDescriptorSerial && !serial && descriptor->iSerialNumber == 3)
			serial = driver->stringDescriptorSerial;
		stringCounts[driverCount] = 0;
		for (string = driver->stringDescriptors; string && string->bLength; string++)
			stringCounts[driverCount]++;
		strings += stringCounts[driverCount++];
	}
	if (usbVersion < 0x200 || speeds != 2) {
		speeds = 1;
		descriptorBytes = 20;
		state->highSpeedDevice = NULL;
		state->highSpeedConfiguration = NULL;
	} else {
		descriptorBytes = 40;
	}
	if (strings && (unsigned int)(descriptorBytes + strings * 64 + 0x100) > 0x1000)
		return SCE_UDCD_ERROR_WAIT_TIMEOUT;
	memset(&options, 0, sizeof(options));
	options.size = sizeof(options);
	options.attr = 0x200000;
	state->deviceMemBlock = sceKernelAllocMemBlockForKernel("SceUdcdDevDesc", SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_ROOT_RW,
						    0x1000, &options);
	if (state->deviceMemBlock < 0 ||
	    sceKernelGetMemBlockBase(state->deviceMemBlock, &base) < 0)
		return SCE_UDCD_ERROR_WAIT_TIMEOUT;
	device = base;
	base = device + 1;
	state->fullSpeedDevice = device;
	__builtin_memcpy(device, state->drivers->descriptor, sizeof(*device));
	state->fullSpeedDevice->bcdUSB = usbVersion;
	state->fullSpeedDevice->bMaxPacketSize0 = packetSize;
	if (speeds == 2) {
		device = base;
		base = device + 1;
		state->highSpeedDevice = device;
		__builtin_memcpy(device, state->drivers->descriptor_hi, sizeof(*device));
		for (driver = state->drivers->link; driver; driver = driver->link) {
			usbVersion = driver->descriptor_hi->bcdUSB;
			if (usbVersion < state->highSpeedDevice->bcdUSB)
				state->highSpeedDevice->bcdUSB = usbVersion;
		}
	}
	string = base;
	for (index = 0; index < 3; index++)
		state->builtInStringDescriptors[index] = string + index;
	base = string + 3;
	state->fullSpeedDevice->iManufacturer = 0;
	state->fullSpeedDevice->idVendor = 0x54c;
	state->fullSpeedDevice->idProduct = productId;
	state->fullSpeedDevice->iProduct = 0;
	state->stringDescriptorCount = 0;
	memcpy(state->builtInStringDescriptors[0], &udcdManufacturerString,
	       sizeof(udcdManufacturerString));
	if (product)
		*state->builtInStringDescriptors[1] = *product;
	else
		memcpy(state->builtInStringDescriptors[1], &udcdProductString,
		       sizeof(udcdProductString));
	state->fullSpeedDevice->iManufacturer = 1;
	state->fullSpeedDevice->iProduct = 2;
	state->stringDescriptorCount = 2;
	if (serial) {
		*state->builtInStringDescriptors[2] = *serial;
		state->fullSpeedDevice->iSerialNumber = 3;
		state->stringDescriptorCount = 3;
	} else {
		state->fullSpeedDevice->iSerialNumber = 0;
	}
	if (speeds == 2) {
		state->highSpeedDevice->iManufacturer = state->fullSpeedDevice->iManufacturer;
		state->highSpeedDevice->idVendor = state->fullSpeedDevice->idVendor;
		state->highSpeedDevice->idProduct = state->fullSpeedDevice->idProduct;
		state->highSpeedDevice->iProduct = state->fullSpeedDevice->iProduct;
		state->highSpeedDevice->iSerialNumber = state->fullSpeedDevice->iSerialNumber;
	}
	if (!strings) {
		state->stringDescriptors = NULL;
	} else {
		cursor = base;
		state->stringDescriptors = cursor;
		for (driver = state->drivers, count = stringCounts; driver;
		     driver = driver->link) {
			if (*count++) {
				cursor = memcpy(cursor, driver->stringDescriptors, count[-1] * 64);
				cursor += count[-1];
			}
		}
		cursor->bLength = 0;
	}
	state->languageDescriptor = state->stringDescriptorCount || state->stringDescriptors ?
		&udcdLanguageDescriptors[bus] : NULL;
	sceKernelDcacheCleanRange(state->fullSpeedDevice, 0x1000);
	state->fullSpeedConfiguration = udcdBuildConfiguration(1, stringCounts, bus);
	if (!state->fullSpeedConfiguration)
		return UDCD_ERROR_BUILD_CONFIG_FAILED;
	if (!state->highSpeedDevice)
		return 0;
	state->highSpeedConfiguration = udcdBuildConfiguration(2, stringCounts, bus);
	return state->highSpeedConfiguration ? 0 : UDCD_ERROR_BUILD_CONFIG_FAILED;
}

/* Original name unknown. Route interface/endpoint/device control requests. */
int udcdDispatchDriverRequest(SceKernelIntrStatus *status, int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	SceUdcdDriver *driver = state->drivers;
	SceUdcdEndpoint *endpoint;
	SceUdcdInterface *interface;
	unsigned int recipient = state->controlRequest.bmRequestType & 0x1f;
	unsigned int number;
	int index, result = -1, callbackResult;

	switch (recipient) {
	case 1:
		number = state->controlRequest.wIndex & 0xff;
		for (; driver; driver = driver->link) {
			interface = driver->interface;
			if ((int)number < interface->interfaceNumber + interface->numInterfaces) {
				if (driver->processRequest) {
					sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, *status);
					result = driver->processRequest(1, number - interface->interfaceNumber,
									&state->controlRequest, driver->user_data);
					*status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
				}
				for (driver = driver->link; driver; driver = driver->link)
					udcdCallDriverRequest(driver, 1, -1, state, status);
				return result;
			}
			udcdCallDriverRequest(driver, 1, -1, state, status);
		}
		return -1;
	case 2:
		number = state->controlRequest.wIndex & 0xf;
		for (; driver; driver = driver->link) {
			endpoint = driver->endpoints;
			for (index = 0; index < driver->numEndpoints; index++, endpoint++) {
				if ((unsigned int)endpoint->endpointNumber == number) {
					if (driver->processRequest) {
						sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, *status);
						result = driver->processRequest(2, endpoint->driverEndpointNumber,
										&state->controlRequest, driver->user_data);
						*status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
					}
					for (driver = driver->link; driver; driver = driver->link)
						udcdCallDriverRequest(driver, 2, -1, state, status);
					return result;
				}
			}
			udcdCallDriverRequest(driver, 2, -1, state, status);
		}
		return -1;
	}
	for (; driver; driver = driver->link) {
		if (!driver->processRequest)
			continue;
		sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, *status);
		callbackResult = driver->processRequest(recipient, 0, &state->controlRequest,
							driver->user_data);
		if (callbackResult >= 0)
			result = callbackResult;
		*status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
	}
	return result;
}

/* Original names/controller operation unknown. Registered per-bus callbacks. */
int udcdCallBusTwoOperation(int args, void *argp)
{
	SceKernelIntrStatus status;

	status = sceKernelSpinlockLowLockCpuSuspendIntr(&udcdBuses[2].lock);
	UDCD_OPERATION(2, clearQueues)(2);
	sceKernelSpinlockLowUnlockCpuResumeIntr(&udcdBuses[2].lock, status);
	return 0;
}

int udcdCallBusOneOperation(int args, void *argp)
{
	SceKernelIntrStatus status;

	status = sceKernelSpinlockLowLockCpuSuspendIntr(&udcdBuses[1].lock);
	UDCD_OPERATION(1, clearQueues)(1);
	sceKernelSpinlockLowUnlockCpuResumeIntr(&udcdBuses[1].lock, status);
	return 0;
}

/* Original name unknown. Validate queued requests and obtain their DMA address. */
int udcdValidateRequests(SceUdcdDeviceRequest *request, int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	int endpointNumber;

	if (state->controllerState != UDCD_CONTROLLER_STARTED || state->cableState != SCE_UDCD_STATUS_CABLE_CONNECTED ||
	    state->connectionState == SCE_UDCD_STATUS_CONNECTION_SUSPENDED || state->suspendState == UDCD_BUS_SUSPENDED)
		return SCE_UDCD_ERROR_BUS_DRIVER_NOT_STARTED;
	if (state->requestBlocked == 1)
		return UDCD_ERROR_REQUEST_BLOCKED;
	if (!request)
		return UDCD_ERROR_INVALID_REQUEST;
	if (!request->endpoint)
		return UDCD_ERROR_INVALID_ENDPOINT;
	endpointNumber = request->endpoint->endpointNumber;
	if (!endpointNumber) {
		if (request->next)
			return UDCD_ERROR_CHAINED_EP0;
		do {
			if ((unsigned int)request->returnCode > 1)
				return SCE_UDCD_ERROR_INVALID_ARGUMENT;
			if (!request->size && request->isControlRequest == 1)
				return UDCD_ERROR_EMPTY_CONTROL_REQ;
			request = request->next;
			if (!request)
				return 0;
		} while (!request->endpoint->endpointNumber);
		return UDCD_ERROR_MIXED_ENDPOINTS;
	}
	do {
		if ((unsigned int)request->returnCode > 1)
			return SCE_UDCD_ERROR_INVALID_ARGUMENT;
		if (!request->size && request->isControlRequest == 1)
			return UDCD_ERROR_EMPTY_CONTROL_REQ;
		if (!(request->attributes & SCE_UDCD_DEVICE_REQUEST_ATTR_PHYCONT)) {
			SceKernelVARange virtualRange;
			SceKernelPARange physicalRange;
			SceKernelPAVector vector;

			virtualRange.addr = (uintptr_t)request->data;
			virtualRange.size = request->size;
			vector.size = sizeof(vector);
			vector.capacity = 1;
			/* the original leaves nDataInVector unset: sysmem writes it */
			vector.total = 0;
			vector.pRanges = &physicalRange;
			if (sceKernelVARangeToPAVector(&virtualRange, &vector) < 0)
				return UDCD_ERROR_INVALID_ADDRESS;
			if (vector.total > 1)
				return UDCD_ERROR_NON_CONTIGUOUS;
			request->physicalAddress = (void *)(uintptr_t)vector.pRanges->addr;
		} else {
			uintptr_t physicalAddress;

			if (sceKernelVAtoPA(request->data, &physicalAddress) < 0)
				return UDCD_ERROR_INVALID_ADDRESS;
			request->physicalAddress = (void *)physicalAddress;
		}
		request = request->next;
		if (!request)
			return 0;
	} while (request->endpoint->endpointNumber == endpointNumber);
	return UDCD_ERROR_MIXED_ENDPOINTS;
}

/* Original names unknown. Read and write the activation gate under the bus lock. */
unsigned int udcdGetActivationEnabled(int bus)
{
	SceKernelIntrStatus status;
	unsigned int flag;

	status = sceKernelSpinlockLowLockCpuSuspendIntr(&udcdBuses[bus].lock);
	flag = udcdBuses[bus].activationEnabled;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&udcdBuses[bus].lock, status);
	return flag;
}

int udcdSetActivationEnabled(unsigned int flag, int bus)
{
	SceKernelIntrStatus status;

	status = sceKernelSpinlockLowLockCpuSuspendIntr(&udcdBuses[bus].lock);
	udcdBuses[bus].activationEnabled = flag;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&udcdBuses[bus].lock, status);
	return 0;
}

/* the event names of each bus (one table: Sony indexes all three from one pointer) */
static const struct {
	const char *connect[3];
	const char *phyReady[3];
	const char *callback[3];
} s_eventNames = {
	{ "SceUdcd0Connect", "SceUdcd1Connect", "SceUdcd2Connect" },
	{ "SceUdcd0PhyReady", "SceUdcd1PhyReady", "SceUdcd2PhyReady" },
	{ "SceUdcd0Connect", "SceUdcd1Connect", "SceUdcd2Connect" },
};

int module_start(SceSize args, void *argp)
{
	struct udcdBusState *state;
	SceKernelProcEventHandler handler;
	SceUdcdStringDescriptor *language;
	int bus;

	for (bus = 0; bus < 3; bus++) {
		state = &udcdBuses[bus];
		state->controllerState = UDCD_CONTROLLER_STOPPED;
		state->resumeControllerState = UDCD_CONTROLLER_STOPPED;
		state->controllerDriverState = UDCD_CONTROLLER_DRIVER_ABSENT;
		state->suspendState = UDCD_BUS_SUSPENDED;
		state->cableState = SCE_UDCD_STATUS_CABLE_DISCONNECTED;
		state->connectionState = SCE_UDCD_STATUS_CONNECTION_NEW;
		state->activationEnabled = 1;
		state->deviceInformation.lastEvent = 8;
		state->deviceInformation.eventDetail = 0xffff;
		state->systemSuspended = 0;
		state->deviceMemBlock = 0;
		state->fullSpeedConfigMemBlock = 0;
		state->highSpeedConfigMemBlock = 0;
		state->descriptorMemBlock = 0;
		state->driverSetting = 0;
		state->alarmTickTimer = -1;
		state->callbackEvent = sceKernelCreateSimpleEvent(s_eventNames.callback[bus], 0, 0, NULL);
		state->callbackProcess = -1;
		state->callbackThread = -1;
		state->lock = 0;
		state->phyReadyEvent = sceKernelCreateEventFlag(s_eventNames.phyReady[bus], 0x9000, 0, NULL);
		if (state->phyReadyEvent < 0)
			return SCE_KERNEL_START_FAILED;
		if (bus == 0)
			continue;
		if (bus == 2) {
			state->startController = udcdInitializeBusTwo;
			state->stopController = udcdCallBusTwoOperation;
		} else {
			state->startController = udcdInitializeBusOne;
			state->stopController = udcdCallBusOneOperation;
		}
		/* the language string descriptor: English (US) */
		language = &udcdLanguageDescriptors[bus];
		language->bLength = 4;
		language->bDescriptorType = 3;
		__builtin_memcpy(language->bString, u"\x0409", sizeof(language->bString[0]));
		state->chargingEnabled = 0;
		state->stateEvent = sceKernelCreateEventFlag(s_eventNames.connect[bus], 0x9000, 0, NULL);
		if (state->stateEvent < 0)
			return SCE_KERNEL_START_FAILED;
	}
	udcdInitializeDriverList(1);
	udcdBuses[1].controllerDriverState = UDCD_CONTROLLER_DRIVER_STOPPED;
	udcdInitializeDriverList(2);
	udcdBuses[2].controllerDriverState = UDCD_CONTROLLER_DRIVER_STOPPED;
	if (udcdInitializeControllers() < 0)
		return SCE_KERNEL_START_FAILED;
	handler.size = sizeof(handler);
	handler.create = NULL;
	handler.exit = NULL;
	handler.kill = udcdProcessKill;
	handler.suspend = udcdProcessEvent;
	handler.resume = NULL;
	handler.notify = NULL;
	state->procEventHandler = sceKernelRegisterProcEventHandler("SceUdcd", &handler, NULL);
	if (state->procEventHandler >= 0)
		state->mtpProcess = -1;
	return SCE_KERNEL_START_SUCCESS;
}

/* Original names unknown. Driver callbacks run with the bus lock released. */
void udcdAttachDrivers(SceKernelIntrStatus *intrStatus, int bus)
{
	SceUdcdDriver *driver;

	sceKernelSpinlockLowUnlockCpuResumeIntr(&udcdBuses[bus].lock,
					       *intrStatus);
	for (driver = udcdBuses[bus].drivers; driver; driver = driver->link) {
		if (driver->attach)
			driver->attach(udcdBuses[bus].usbVersion,
				       driver->user_data);
	}
	*intrStatus = sceKernelSpinlockLowLockCpuSuspendIntr(
						&udcdBuses[bus].lock);
}

void udcdDetachDrivers(SceKernelIntrStatus *intrStatus, int bus)
{
	SceUdcdDriver *driver;

	sceKernelSpinlockLowUnlockCpuResumeIntr(&udcdBuses[bus].lock,
					       *intrStatus);
	for (driver = udcdBuses[bus].drivers; driver; driver = driver->link) {
		if (driver->detach)
			driver->detach(driver->user_data);
	}
	*intrStatus = sceKernelSpinlockLowLockCpuSuspendIntr(
						&udcdBuses[bus].lock);
}

/* Original name unknown. Serialize descriptors without SDK pointer fields. */
int udcdSerializeConfiguration(const SceUdcdConfigDescriptor *config,
			       void *buffer)
{
	struct udcdWireConfiguration *header = buffer;
	unsigned char *cursor = (unsigned char *)(header + 1);
	const SceUdcdInterfaceSettings *settings;
	const SceUdcdInterfaceDescriptor *interface;
	const SceUdcdEndpointDescriptor *endpoint;
	struct udcdWireInterface *wireInterface;
	struct udcdWireEndpoint *wireEndpoint;
	int interfaceIndex, alternateIndex, endpointIndex;

	__builtin_memcpy(header, config, sizeof(*header));
	settings = config->settings;
	for (interfaceIndex = 0; interfaceIndex < config->bNumInterfaces;
	     interfaceIndex++, settings++) {
		interface = settings->descriptors;
		for (alternateIndex = 0;
		     alternateIndex < (int)settings->numDescriptors;
		     alternateIndex++, interface++) {
			wireInterface = (struct udcdWireInterface *)cursor;
			__builtin_memcpy(wireInterface, interface, sizeof(*wireInterface));
			cursor = (unsigned char *)(wireInterface + 1);
			if (interface->extraLength) {
				if ((unsigned int)interface->extraLength > 0xfffe)
					return UDCD_ERROR_EXTRA_DESC_TOO_LARGE;
				cursor = memcpy(cursor, interface->extra,
						interface->extraLength);
				cursor += interface->extraLength;
			}
			endpoint = interface->endpoints;
			for (endpointIndex = 0;
			     endpointIndex < interface->bNumEndpoints;
			     endpointIndex++, endpoint++) {
				wireEndpoint = (struct udcdWireEndpoint *)cursor;
				__builtin_memcpy(wireEndpoint, endpoint, sizeof(*wireEndpoint));
				cursor = (unsigned char *)(wireEndpoint + 1);
				if (endpoint->extraLength) {
					cursor = memcpy(cursor, endpoint->extra,
							endpoint->extraLength);
					cursor += endpoint->extraLength;
				}
			}
		}
	}
	return 0;
}

int sceUdcdInit(int bus)
{
	int (*operation)(int bus) = UDCD_OPERATION(bus, resume);
	int result;

	if (!operation)
		return SCE_UDCD_ERROR_INVALID_ARGUMENT;
	result = operation(bus);
	return result < 0 ? result : 0;
}

int sceUdcdEnd(int bus)
{
	int (*operation)(int bus) = UDCD_OPERATION(bus, suspend);
	int result;

	if (!operation)
		return SCE_UDCD_ERROR_INVALID_ARGUMENT;
	result = operation(bus);
	return result < 0 ? result : 0;
}

/* Original name unknown. Build the standard USB device-qualifier descriptor. */
static inline __attribute__((always_inline)) void udcdFillDeviceQualifier(
	const SceUdcdDeviceDescriptor *device,
	SceUdcdDeviceQualifierDescriptor *qualifier)
{
	__builtin_memcpy(qualifier, device, 8);
	qualifier->bLength = 10;
	qualifier->bDescriptorType = 6;
	qualifier->bNumConfigurations = device->bNumConfigurations;
	qualifier->bReserved = 0;
}

void udcdMakeDeviceQualifier(const SceUdcdDeviceDescriptor *device,
			     SceUdcdDeviceQualifierDescriptor *qualifier)
{
	udcdFillDeviceQualifier(device, qualifier);
}

/* Original name unknown. Allocate one page for the USB descriptor responses. */
int udcdAllocateDescriptorData(int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	SceKernelAllocMemBlockKernelOpt options = { .size = sizeof(options), .attr = 0x200000 };
	SceUdcdDeviceQualifierDescriptor *qualifier;
	unsigned char *base;
	unsigned int required;
	int result;

	required = (state->fullSpeedConfiguration->configDescriptors->wTotalLength +
		    63U) & ~63U;
	if (state->highSpeedConfiguration) {
		required += (state->highSpeedConfiguration->configDescriptors->wTotalLength +
			     63U) & ~63U;
		required += 2 * sizeof(*qualifier);
	} else {
		required += sizeof(*qualifier);
	}
	if (required > 0x1000)
		return SCE_UDCD_ERROR_WAIT_TIMEOUT;
	result = sceKernelAllocMemBlockForKernel("SceUdcdGetDescData", SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_ROOT_RW,
				       0x1000, &options);
	state->descriptorMemBlock = result;
	if (result < 0 || sceKernelGetMemBlockBase(result, (void **)&base) < 0)
		return SCE_UDCD_ERROR_WAIT_TIMEOUT;
	state->fullSpeedDescriptorData = base;
	base += (state->fullSpeedConfiguration->configDescriptors->wTotalLength +
		 63U) & ~63U;
	if (state->highSpeedConfiguration) {
		state->highSpeedDescriptorData = base;
		base += (state->highSpeedConfiguration->configDescriptors->wTotalLength +
			 63U) & ~63U;
		qualifier = (SceUdcdDeviceQualifierDescriptor *)base;
		state->fullSpeedQualifier = qualifier;
		state->highSpeedQualifier = qualifier + 1;
		base += 2 * sizeof(*qualifier);
	} else {
		qualifier = (SceUdcdDeviceQualifierDescriptor *)base;
		state->fullSpeedQualifier = qualifier;
		base += sizeof(*qualifier);
	}
	udcdFillDeviceQualifier(state->fullSpeedDevice, qualifier);
	result = udcdSerializeConfiguration(state->fullSpeedConfiguration->configDescriptors,
					    state->fullSpeedDescriptorData);
	if (result < 0)
		return result;
	if (state->highSpeedConfiguration) {
		udcdFillDeviceQualifier(state->highSpeedDevice,
					state->highSpeedQualifier);
		result = udcdSerializeConfiguration(state->highSpeedConfiguration->configDescriptors,
						    state->highSpeedDescriptorData);
		if (result < 0)
			return result;
	}
	sceKernelDcacheCleanRange(state->fullSpeedDescriptorData, 0x1000);
	return 0;
}
