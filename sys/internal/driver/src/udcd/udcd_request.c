/*
 * SceUdcd: control requests, endpoint request queues, interface settings and
 * bus activation. Sony's file name is unknown; one file per address range.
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

/* Original name unknown. Shut down a controller and release its descriptors. */
int udcdDeactivateBus(int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	SceKernelIntrStatus status;
	SceUdcdDriver *driver;
	int result, index;

	status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
	if (state->controllerDriverState == UDCD_CONTROLLER_DRIVER_ABSENT) {
		result = SCE_UDCD_ERROR_ALREADY_DONE;
		goto unlock;
	}
	if (state->systemSuspended == 1) {
		result = UDCD_ERROR_SUSPENDED;
		goto unlock;
	}
	if (state->controllerState == UDCD_CONTROLLER_STOPPED) {
		result = SCE_UDCD_ERROR_INVALID_ARGUMENT;
		goto unlock;
	}
	state->deviceInformation.lastEvent = 0x20000;
	result = UDCD_OPERATION(bus, stop)(bus, &status);
	if (result < 0)
		goto unlock;
	result = SCE_UDCD_ERROR_WAIT_CANCEL;
	if (sceKernelFreeMemBlock(state->descriptorMemBlock) < 0)
		goto unlock;
	state->descriptorMemBlock = 0;
	if (sceKernelFreeMemBlock(state->deviceMemBlock) < 0)
		goto unlock;
	state->deviceMemBlock = 0;
	if (sceKernelFreeMemBlock(state->fullSpeedConfigMemBlock) < 0)
		goto unlock;
	state->fullSpeedConfigMemBlock = 0;
	if (state->highSpeedConfiguration) {
		if (sceKernelFreeMemBlock(state->highSpeedConfigMemBlock) < 0)
			goto unlock;
		state->highSpeedConfigMemBlock = 0;
	}
	state->controllerState = UDCD_CONTROLLER_STOPPED;
	state->resumeControllerState = UDCD_CONTROLLER_STOPPED;
	state->deviceInformation.eventDetail = state->pendingEventDetail;
	state->connectionState = SCE_UDCD_STATUS_CONNECTION_NEW;
	state->pendingEventDetail = 0;
	udcdUpdateStateEvent(bus);
	for (index = 1; index < 8; index++)
		state->endpoints[index].endpoint = NULL;
	for (driver = state->drivers; driver; driver = driver->link) {
		driver->endpoints[0].endpointNumber = 0;
		for (index = 1; index < driver->numEndpoints; index++)
			driver->endpoints[index].endpointNumber = 0;
	}
	state->languageDescriptor = NULL;
	state->stringDescriptorCount = 0;
	state->busPowered = 0;
	result = 0;
unlock:
	sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, status);
	return result;
}

int SceUdcdForDriver_FDC10F93(int bus)
{
	struct udcdBusState *state;
	SceKernelIntrStatus status;
	unsigned int enabled;

	if (bus != 1 && bus != 2)
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	state = &udcdBuses[bus];
	status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
	enabled = state->activationEnabled;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, status);
	return enabled ? udcdDeactivateBus(bus) : SCE_UDCD_ERROR_DRIVER_IN_PROGRESS;
}

int sceUdcdDeactivate(void)
{
	struct udcdBusState *state = &udcdBuses[2];
	SceKernelIntrStatus status;
	unsigned int enabled;

	status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
	enabled = state->activationEnabled;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, status);
	return enabled ? udcdDeactivateBus(2) : SCE_UDCD_ERROR_DRIVER_IN_PROGRESS;
}

static inline __attribute__((always_inline)) void udcdInitializeControlTransfer(
	struct udcdBusState *state)
{
	SceUdcdDeviceRequest *transfer = &state->controlTransfer;

	transfer->endpoint = &state->controlEndpoint;
	transfer->data = NULL;
	transfer->size = 0;
	transfer->onComplete = NULL;
	transfer->next = NULL;
	transfer->unused = NULL;
	transfer->attributes = 0;
	transfer->transmitted = 0;
	transfer->isControlRequest = 1;
	transfer->returnCode = 1;
}

static inline __attribute__((always_inline)) int udcdQueueRequest(
	SceUdcdDeviceRequest *request, SceKernelIntrStatus *status, int bus,
	int receive)
{
	struct udcdBusState *state = &udcdBuses[bus];
	SceUdcdDeviceRequest *tail, *next;
	struct udcdEndpointState *endpoint;
	int number;

	if (__builtin_expect(state->controllerState != UDCD_CONTROLLER_STARTED, 0))
		return SCE_UDCD_ERROR_BUS_DRIVER_NOT_STARTED;
	number = request->endpoint->endpointNumber;
	endpoint = &state->endpoints[number];
	tail = endpoint->requestTail;
	if (number) {
		request->transmitted = 0;
		request->returnCode = receive ? 3 : 2;
		if (tail)
			tail->next = request;
		else
			endpoint->requestHead = request;
		tail = request;
		for (next = request->next; next; next = next->next) {
			next->transmitted = 0;
			next->returnCode = receive ? 3 : 2;
			tail = next;
		}
		endpoint->requestTail = tail;
	} else {
		if (__builtin_expect(tail != NULL, 0))
			return SCE_UDCD_ERROR_DRIVER_IN_PROGRESS;
		request->transmitted = 0;
		request->returnCode = receive ? 3 : 2;
		endpoint->requestHead = request;
		endpoint->requestTail = request;
	}
	if (receive)
		UDCD_OPERATION(bus, receiveRequest)(number, status, bus);
	else
		UDCD_OPERATION(bus, submitRequest)(number, status, bus);
	return 0;
}

static inline __attribute__((always_inline)) int udcdQueueControlTransfer(
	SceKernelIntrStatus *status, int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];

	return udcdQueueRequest(&state->controlTransfer, status, bus, 0);
}

/* Original name unknown. Answer GET_INTERFACE using the selected alternate. */
int udcdGetInterfaceRequest(const SceUdcdConfigDescriptor *config,
			  SceKernelIntrStatus *status, int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	int number = state->controlRequest.wIndex & 0xff;
	SceUdcdInterfaceSettings *settings;
	int index;

	if (state->connectionState != SCE_UDCD_STATUS_CONNECTION_ESTABLISHED)
		return -1;
	settings = config->settings;
	for (index = 0; index < config->bNumInterfaces; index++, settings++) {
		if (index == number) {
			state->controlTransfer.data = &settings->alternateSetting;
			state->controlTransfer.size = 1;
			return udcdQueueControlTransfer(status, bus);
		}
	}
	return -1;
}

/* Original name unknown. Dispatch the standard/class/vendor request type. */
int udcdDispatchControlRequest(SceKernelIntrStatus *status, int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	unsigned int type = state->controlRequest.bmRequestType & 0x60;

	if (type == 0x20 || type == 0x40)
		return udcdDispatchDriverRequest(status, bus) >> 31;
	if (type)
		return -1;
	return UDCD_OPERATION(bus, processRequest)(&state->controlRequest,
							status, bus);
}

/* Original name unknown. Broadcast the completion notification. */
static inline __attribute__((always_inline)) void udcdBroadcastControlRequest(
	SceKernelIntrStatus *status, int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	SceUdcdDriver *driver = state->drivers;
	unsigned int recipient;

	if (state->connectionState != SCE_UDCD_STATUS_CONNECTION_ESTABLISHED)
		return;
	recipient = state->controlRequest.bmRequestType & 0x1f;
	for (; driver; driver = driver->link)
		udcdCallDriverRequest(driver, recipient, -1, state, status);
}

void udcdNotifyControlRequest(SceKernelIntrStatus *status, int bus)
{
	udcdBroadcastControlRequest(status, bus);
}

/* Original name unknown. Bus zero is reserved for the controller itself. */
/* out of line in Sony's build */
__attribute__((noinline)) int udcdIsDriverBus(int bus)
{
	return bus == 1 || bus == 2;
}

/* Original name unknown. Validate the full/high-speed descriptor pair. */
int udcdValidateDriverDescriptors(const SceUdcdDriver *driver)
{
	const SceUdcdDeviceDescriptor *device = driver->descriptor;
	const SceUdcdConfiguration *config;
	const SceUdcdEndpointDescriptor *endpoint;
	const SceUdcdInterfaceSettings *settings;
	unsigned int transferType;
	int index, packetSize;

	if (!device)
		return UDCD_ERROR_MISSING_DESCRIPTOR;
	config = driver->configuration;
	if (!config)
		return UDCD_ERROR_MISSING_DESCRIPTOR;
	switch (device->bMaxPacketSize0) {
	case 8:
	case 16:
	case 32:
	case 64:
		break;
	default:
		return UDCD_ERROR_INVALID_DEVICE_DESC;
	}
	if (!config->configDescriptors || !config->settings)
		return UDCD_ERROR_MISSING_DESCRIPTOR;
	settings = config->settings;
	for (index = 0; index < config->configDescriptors->bNumInterfaces; index++, settings++) {
		if ((int)settings->numDescriptors > 2)
			return UDCD_ERROR_INVALID_INTERFACE;
	}
	if (!config->interfaceDescriptors)
		return UDCD_ERROR_MISSING_DESCRIPTOR;
	endpoint = config->endpointDescriptors;
	if (endpoint) {
		for (; endpoint->bLength; endpoint++) {
			packetSize = endpoint->wMaxPacketSize;
			transferType = endpoint->bmAttributes & 3;
			if (transferType != 2) {
				if (transferType == 3) {
					if (packetSize > 64)
						return UDCD_ERROR_ENDPOINT_MISMATCH;
					continue;
				}
				if (transferType == 1) {
					if (packetSize > 1023)
						return UDCD_ERROR_ENDPOINT_MISMATCH;
					continue;
				}
			}
			/* control and bulk */
			switch (packetSize) {
			case 8:
			case 16:
			case 32:
			case 64:
				break;
			default:
				return UDCD_ERROR_ENDPOINT_MISMATCH;
			}
		}
	}
	if (!driver->descriptor_hi)
		return driver->configuration_hi ? UDCD_ERROR_MISSING_DESCRIPTOR : 0;
	config = driver->configuration_hi;
	if (!config)
		return UDCD_ERROR_MISSING_DESCRIPTOR;
	if (device->bcdUSB < 0x200)
		return 0;
	if (driver->descriptor_hi->bMaxPacketSize0 != 64)
		return UDCD_ERROR_INVALID_DEVICE_DESC;
	if (!config->configDescriptors || !config->settings)
		return UDCD_ERROR_MISSING_DESCRIPTOR;
	settings = config->settings;
	for (index = 0; index < config->configDescriptors->bNumInterfaces; index++, settings++) {
		if ((int)settings->numDescriptors > 2)
			return UDCD_ERROR_INVALID_INTERFACE;
	}
	if (!config->interfaceDescriptors)
		return UDCD_ERROR_MISSING_DESCRIPTOR;
	endpoint = config->endpointDescriptors;
	if (endpoint) {
		for (; endpoint->bLength; endpoint++) {
			packetSize = endpoint->wMaxPacketSize;
			transferType = endpoint->bmAttributes & 3;
			if (transferType == 2) {
				if (packetSize != 512)
					return UDCD_ERROR_ENDPOINT_MISMATCH;
			} else if (transferType == 3) {
				if (packetSize > 1024)
					return UDCD_ERROR_ENDPOINT_MISMATCH;
			} else if (transferType == 1) {
				if (packetSize > 1024)
					return UDCD_ERROR_ENDPOINT_MISMATCH;
			} else if (packetSize != 64) {
				return UDCD_ERROR_ENDPOINT_MISMATCH;
			}
		}
	}
	return 0;
}

/* Original name unknown. Answer GET_DESCRIPTOR and OTHER_SPEED_CONFIG. */
int udcdGetDescriptorRequest(SceKernelIntrStatus *status, int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	SceUdcdDeviceRequest *transfer = &state->controlTransfer;
	SceUdcdStringDescriptor *string;
	struct udcdWireConfiguration *config;
	SceUdcdDriver *driver;
	int index = state->controlRequest.wValue & 0xff;
	unsigned int size;
	int remaining, skipped, result = -1;

	udcdInitializeControlTransfer(state);
	size = state->controlRequest.wLength;
	switch (state->controlRequest.wValue >> 8) {
	case 1:
		transfer->data = state->usbVersion == 2 ? state->highSpeedDevice :
							state->fullSpeedDevice;
		if (size > 18)
			size = 18;
		break;
	case 2:
		config = state->usbVersion == 2 ? state->highSpeedDescriptorData :
							state->fullSpeedDescriptorData;
		transfer->data = config;
		config->bDescriptorType = 2;
		goto configuration;
	case 3:
		if (index == 0xee) {
			for (driver = state->drivers; driver; driver = driver->link) {
				if (!strncmp(driver->driverName, "USB_MTP_Driver", 0x40) &&
				    driver->processRequest) {
					sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock,
										*status);
					result = driver->processRequest(
						state->controlRequest.bmRequestType & 0x1f,
						0, &state->controlRequest, driver->user_data);
					*status = sceKernelSpinlockLowLockCpuSuspendIntr(
										&state->lock);
					return result;
				}
			}
			goto notify;
		}
		string = state->languageDescriptor;
		if (!string)
			goto notify;
		if (index) {
			if (index <= state->stringDescriptorCount) {
				string = state->builtInStringDescriptors[index - 1];
			} else {
				string = state->stringDescriptors;
				if (!string)
					goto notify;
				remaining = index - (state->stringDescriptorCount + 1);
				for (skipped = 0; skipped < remaining; skipped++) {
					if (!string->bLength)
						goto notify;
					string++;
				}
				if (!string->bLength)
					goto notify;
			}
		}
		if (size > string->bLength)
			size = string->bLength;
		transfer->data = string;
		break;
	case 6:
		if (!state->highSpeedDevice)
			goto notify;
		transfer->data = state->usbVersion == 2 ? state->fullSpeedQualifier :
							state->highSpeedQualifier;
		if (size > 10)
			size = 10;
		break;
	case 7:
		if (!state->highSpeedConfiguration)
			goto notify;
		config = state->usbVersion == 2 ? state->fullSpeedDescriptorData :
							state->highSpeedDescriptorData;
		transfer->data = config;
		config->bDescriptorType = 7;
configuration:
		if (index >= 2)
			goto notify;
		if (size > config->wTotalLength)
			size = config->wTotalLength;
		sceKernelDcacheCleanRange(transfer->data, 0x20);
		break;
	default:
		return udcdDispatchDriverRequest(status, bus);
	}
	transfer->size = size;
	result = udcdQueueControlTransfer(status, bus);
	if (result < 0)
		return result;
notify:
	udcdBroadcastControlRequest(status, bus);
	return result;
}

static inline __attribute__((always_inline)) int udcdSubmitDriverRequest(
	SceUdcdDeviceRequest *request, int bus, int receive)
{
	struct udcdBusState *state = &udcdBuses[bus];
	SceKernelIntrStatus status;
	int result;

	result = udcdValidateRequests(request, bus);
	if (result < 0)
		return result;
	status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
	result = udcdQueueRequest(request, &status, bus, receive);
	sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, status);
	return result;
}

/* Original name unknown. Retire the first request and advance its endpoint. */
static inline __attribute__((always_inline)) void udcdRetireRequest(
	struct udcdEndpointState *endpoint, int result,
	SceKernelIntrStatus *status, int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	SceUdcdDeviceRequest *request = endpoint->requestHead;
	SceUdcdDeviceRequest *next;
	SceUdcdEndpoint *driverEndpoint;
	void (*operation)(int endpoint, SceKernelIntrStatus *status, int bus);

	if (!request)
		return;
	next = request->next;
	if (next) {
		endpoint->requestHead = next;
	} else {
		endpoint->requestHead = NULL;
		endpoint->requestTail = NULL;
		if (result == -2)
			result = -3;
	}
	if (state->controllerState == UDCD_CONTROLLER_STARTED) {
		if (endpoint->direction &&
		    (endpoint->direction == 0x80 || request->returnCode == 2))
			operation = UDCD_OPERATION(bus, completeSend);
		else
			operation = UDCD_OPERATION(bus, completeReceive);
		operation(request->endpoint->endpointNumber, status, bus);
		next = endpoint->requestHead;
	}
	driverEndpoint = request->endpoint;
	request->returnCode = result;
	driverEndpoint->transmittedBytes += request->transmitted;
	request->next = NULL;
	if (next && result != -2 && state->controllerState == UDCD_CONTROLLER_STARTED &&
	    state->suspendState != UDCD_BUS_SUSPENDED) {
		if (next->returnCode == 3)
			operation = UDCD_OPERATION(bus, receiveRequest);
		else
			operation = UDCD_OPERATION(bus, submitRequest);
		operation(driverEndpoint->endpointNumber, status, bus);
	}
	if (request->onComplete) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, *status);
		request->onComplete(request);
		*status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
	}
}

void udcdCompleteRequest(struct udcdEndpointState *endpoint, int result,
			 SceKernelIntrStatus *status, int bus)
{
	udcdRetireRequest(endpoint, result, status, bus);
}

/* Original name unknown. Cancel every request for one endpoint. */
static inline __attribute__((always_inline)) int udcdDrainEndpointRequests(
	int number, SceKernelIntrStatus *status, int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	struct udcdEndpointState *endpoint = &state->endpoints[number];
	int result;

	state->requestBlocked = 1;
	if (!number) {
		if (endpoint->requestHead)
			udcdCompleteRequest(endpoint, -2, status, bus);
	} else if (state->controllerState == UDCD_CONTROLLER_STARTED && state->cableState == SCE_UDCD_STATUS_CABLE_CONNECTED &&
		   state->connectionState != SCE_UDCD_STATUS_CONNECTION_SUSPENDED && state->suspendState != UDCD_BUS_SUSPENDED) {
		if (endpoint->requestHead) {
			result = UDCD_OPERATION(bus, cancelRequest)(number, -2, bus);
			if (result == (int)SCE_UDCD_ERROR_DRIVER_IN_PROGRESS) {
				UDCD_OPERATION(bus, abortEndpoint)(number, bus);
				state->requestBlocked = 0;
				return result;
			}
			while (endpoint->requestHead)
				udcdCompleteRequest(endpoint, -2, status, bus);
		}
	} else {
		while (endpoint->requestHead)
			udcdRetireRequest(endpoint, -2, status, bus);
	}
	state->requestBlocked = 0;
	return 0;
}

int udcdCancelEndpointRequests(int number, SceKernelIntrStatus *status, int bus)
{
	return udcdDrainEndpointRequests(number, status, bus);
}

int SceUdcdForDriver_38787672(SceUdcdEndpoint *endpoint)
{
	struct udcdBusState *state = &udcdBuses[2];
	SceKernelIntrStatus status;
	int result;

	if (!endpoint)
		return UDCD_ERROR_INVALID_ENDPOINT;
	status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
	if (state->controllerState == UDCD_CONTROLLER_STARTED)
		result = udcdDrainEndpointRequests(endpoint->endpointNumber, &status, 2);
	else
		result = SCE_UDCD_ERROR_BUS_DRIVER_NOT_STARTED;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, status);
	return result;
}

/* Original name unknown. Cancel a queued request; absent requests succeed. */
static inline __attribute__((always_inline)) int udcdUnlinkRequest(
	SceUdcdDeviceRequest *request, SceKernelIntrStatus *status, int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	struct udcdEndpointState *endpoint;
	SceUdcdDeviceRequest *previous, *current;
	int number, result;

	if (state->controllerState != UDCD_CONTROLLER_STARTED)
		return SCE_UDCD_ERROR_BUS_DRIVER_NOT_STARTED;
	if (!request)
		return UDCD_ERROR_INVALID_REQUEST;
	if (!request->endpoint)
		return UDCD_ERROR_INVALID_ENDPOINT;
	number = request->endpoint->endpointNumber;
	endpoint = &state->endpoints[number];
	previous = endpoint->requestHead;
	if (!previous)
		return 0;
	if (previous == request) {
		if (state->cableState == SCE_UDCD_STATUS_CABLE_CONNECTED && state->connectionState != SCE_UDCD_STATUS_CONNECTION_SUSPENDED &&
		    state->suspendState != UDCD_BUS_SUSPENDED) {
			result = UDCD_OPERATION(bus, cancelRequest)(number, -1, bus);
			if (result == (int)SCE_UDCD_ERROR_DRIVER_IN_PROGRESS)
				return result;
		}
		udcdCompleteRequest(endpoint, -1, status, bus);
		return 0;
	}
	while ((current = previous->next) != NULL) {
		if (current == request) {
			previous->next = current->next;
			current->returnCode = -1;
			current->endpoint->transmittedBytes += current->transmitted;
			current->next = NULL;
			/* Sony leaves requestTail unchanged for a non-head cancellation. */
			if (current->onComplete) {
				sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock,
								*status);
				current->onComplete(current);
				*status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
			}
			return 0;
		}
		previous = current;
	}
	return 0;
}

int udcdCancelRequest(SceUdcdDeviceRequest *request,
		      SceKernelIntrStatus *status, int bus)
{
	return udcdUnlinkRequest(request, status, bus);
}

/* Original names unknown. Locked request-cancellation exports. */
int SceUdcdForDriver_AA5FD90E(SceUdcdDeviceRequest *request)
{
	struct udcdBusState *state = &udcdBuses[2];
	SceKernelIntrStatus status;
	int result;

	status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
	result = udcdUnlinkRequest(request, &status, 2);
	sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, status);
	return result;
}

int SceUdcdForDriver_03781649(SceUdcdDeviceRequest *request, int bus)
{
	struct udcdBusState *state;
	SceKernelIntrStatus status;
	int result;

	if (bus != 1 && bus != 2)
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	state = &udcdBuses[bus];
	status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
	result = udcdUnlinkRequest(request, &status, bus);
	sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, status);
	return result;
}

int sceUdcdReqSend(SceUdcdDeviceRequest *request)
{
	return udcdSubmitDriverRequest(request, 2, 0);
}

int sceUdcdReqSendInternal(SceUdcdDeviceRequest *request, int bus)
{
	if (bus != 1 && bus != 2)
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	return udcdSubmitDriverRequest(request, bus, 0);
}

int sceUdcdReqRecv(SceUdcdDeviceRequest *request)
{
	return udcdSubmitDriverRequest(request, 2, 1);
}

int sceUdcdReqRecvInternal(SceUdcdDeviceRequest *request, int bus)
{
	if (bus != 1 && bus != 2)
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	return udcdSubmitDriverRequest(request, bus, 1);
}

/* Original name unknown. Replace an interface's active endpoint setting. */
int udcdSetInterfaceSetting(unsigned int number, int alternate,
			    SceUdcdConfigDescriptor *config,
			    SceKernelIntrStatus *status, int bus)
{
	SceUdcdInterfaceSettings *settings = config->settings;
	SceUdcdInterfaceDescriptor *descriptor, *oldDescriptor;
	SceUdcdEndpointDescriptor *endpoint;
	int interfaceIndex, settingIndex, endpointIndex, result;
	unsigned int endpointNumber;

	for (interfaceIndex = 0; interfaceIndex < config->bNumInterfaces;
	     interfaceIndex++, settings++) {
		descriptor = settings->descriptors;
		if (descriptor->bInterfaceNumber != number)
			continue;
		if (alternate < 0) {
			alternate = 0;
		} else {
			if ((int)settings->numDescriptors <= 0)
				continue;
			for (settingIndex = 0; settingIndex < (int)settings->numDescriptors;
			     settingIndex++) {
				oldDescriptor = &descriptor[settingIndex];
				if (oldDescriptor->bAlternateSetting != settings->alternateSetting)
					continue;
				endpoint = oldDescriptor->endpoints;
				for (endpointIndex = 0;
				     endpointIndex < oldDescriptor->bNumEndpoints;
				     endpointIndex++, endpoint++) {
					endpointNumber = endpoint->bEndpointAddress & 0xf;
					udcdCancelEndpointRequests(endpointNumber, status, bus);
					UDCD_OPERATION(bus, abortEndpoint)(endpointNumber, bus);
				}
				break;
			}
			descriptor = settings->descriptors;
		}
		for (settingIndex = 0; settingIndex < (int)settings->numDescriptors;
		     settingIndex++, descriptor++) {
			if (descriptor->bAlternateSetting != (unsigned int)alternate)
				continue;
			endpoint = descriptor->endpoints;
			settings->alternateSetting = alternate;
			for (endpointIndex = 0; endpointIndex < descriptor->bNumEndpoints;
			     endpointIndex++, endpoint++) {
				result = UDCD_OPERATION(bus, configureEndpoint)(endpoint, bus);
				if (result < 0)
					return result;
			}
			return 0;
		}
	}
	return UDCD_ERROR_NO_THREAD;
}

/* Original name unknown. Initialize every interface to alternate zero. */
int udcdInitializeInterfaceSettings(SceUdcdConfigDescriptor *config,
				    SceKernelIntrStatus *status, int bus)
{
	int number, result;

	for (number = 0; number < config->bNumInterfaces; number++) {
		result = udcdSetInterfaceSetting(number, -1, config, status, bus);
		if (result < 0)
			return result;
	}
	return 0;
}

/* Original name unknown. Assign composite interfaces and activate the bus. */
static inline __attribute__((always_inline)) int udcdActivateBusImpl(
	unsigned int productId, unsigned int policy, int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	SceKernelIntrStatus status;
	SceUdcdDriver *driver, *previous, *selected, *last;
	SceUdcdInterface *interface;
	int occupied[8];
	int index, count, number, nextNumber, result;

	status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
	if (state->controllerDriverState == UDCD_CONTROLLER_DRIVER_ABSENT) {
		result = SCE_UDCD_ERROR_ALREADY_DONE;
		goto unlock;
	}
	if (state->systemSuspended == 1) {
		result = UDCD_ERROR_SUSPENDED;
		goto unlock;
	}
	if (state->controllerDriverState == UDCD_CONTROLLER_DRIVER_STOPPED) {
		result = SCE_UDCD_ERROR_BUS_DRIVER_NOT_STARTED;
		goto unlock;
	}
	if (state->controllerState == UDCD_CONTROLLER_STARTED) {
		result = SCE_UDCD_ERROR_INVALID_ARGUMENT;
		goto unlock;
	}
	if (!state->drivers) {
		result = UDCD_ERROR_DRIVER_NOT_REGISTERED;
		goto unlock;
	}
	if (policy > 1) {
		result = UDCD_ERROR_INVALID_POLICY;
		goto unlock;
	}
	state->busPowered = policy;
	if (state->drivers->link) {
		for (driver = state->drivers; driver; driver = driver->link) {
			if (driver->descriptor->bDeviceClass) {
				result = UDCD_ERROR_INVALID_DEVICE_DESC;
				goto unlock;
			}
		}
	}
	for (index = 1; index < 8; index++) {
		state->endpoints[index].endpoint = NULL;
		state->endpoints[index].requestHead = NULL;
		state->endpoints[index].requestTail = NULL;
	}
	for (driver = state->drivers; driver; driver = driver->link) {
		driver->endpoints[0].endpointNumber = 0;
		for (index = 1; index < driver->numEndpoints; index++)
			driver->endpoints[index].endpointNumber = 0;
	}
	for (driver = state->drivers; driver; driver = driver->link)
		driver->interface->interfaceNumber = -1;
	for (index = 0; index < 8; index++)
		occupied[index] = -2;
	result = UDCD_ERROR_INVALID_INTERFACE;
	for (driver = state->drivers; driver; driver = driver->link) {
		interface = driver->interface;
		if (interface->expectNumber == -1)
			continue;
		number = interface->expectNumber;
		count = interface->numInterfaces;
		for (index = number; index < number + count; index++) {
			if (occupied[index] != -2)
				goto cleanup;
			occupied[index] = number;
		}
		interface->interfaceNumber = number;
	}
	for (number = 0; number < (int)state->interfaceCount; number++) {
		if (occupied[number] != -2)
			continue;
		for (driver = state->drivers; driver; driver = driver->link) {
			interface = driver->interface;
			if (interface->expectNumber != -1 || interface->interfaceNumber != -1)
				continue;
			count = interface->numInterfaces;
			if (count <= 0) {
				interface->interfaceNumber = number;
				goto cleanup;
			}
			for (index = 1; index < count; index++) {
				if (occupied[number + index] != -2)
					break;
			}
			if (index < count)
				continue;
			for (index = 0; index < count; index++)
				occupied[number + index] = number + index;
			interface->interfaceNumber = number;
			break;
		}
		if (occupied[number] == -2)
			goto cleanup;
	}
	last = NULL;
	nextNumber = 0;
	do {
		selected = last ? last->link : state->drivers;
		if (selected && selected->interface->interfaceNumber != nextNumber) {
			for (previous = selected; ; previous = selected) {
				selected = previous->link;
				if (!selected || selected->interface->interfaceNumber == nextNumber)
					break;
			}
			previous->link = selected->link;
			if (last) {
				selected->link = last->link;
				last->link = selected;
			} else {
				selected->link = state->drivers;
				state->drivers = selected;
			}
		}
		nextNumber += selected->interface->numInterfaces;
		last = selected;
	} while (last->link);
	result = udcdAssignEndpointNumbers(bus);
	if (result < 0)
		goto cleanup;
	result = udcdBuildDeviceDescriptors(productId, bus);
	if (result < 0)
		goto cleanup;
	result = udcdAllocateDescriptorData(bus);
	if (result < 0)
		goto cleanup;
	udcdInitializeControlTransfer(state);
	if (state->deviceInformation.lastEvent != 8)
		state->deviceInformation.lastEvent = 2;
	result = UDCD_OPERATION(bus, start)(bus, &status);
	if (result < 0)
		goto cleanup;
	udcdNotifyStateChange(bus);
	if (bus == 2 && SceUdcdForDriver_C0CA5DDB("USB_MTP_Driver") == 2)
		udcdBuses[2].mtpProcess = -1;
	result = 0;
	goto unlock;
cleanup:
	if (state->descriptorMemBlock) {
		sceKernelFreeMemBlock(state->descriptorMemBlock);
		state->descriptorMemBlock = 0;
	}
	if (state->deviceMemBlock) {
		sceKernelFreeMemBlock(state->deviceMemBlock);
		state->deviceMemBlock = 0;
	}
	if (state->fullSpeedConfigMemBlock) {
		sceKernelFreeMemBlock(state->fullSpeedConfigMemBlock);
		state->fullSpeedConfigMemBlock = 0;
	}
	if (state->highSpeedConfigMemBlock) {
		sceKernelFreeMemBlock(state->highSpeedConfigMemBlock);
		state->highSpeedConfigMemBlock = 0;
	}
unlock:
	sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, status);
	return result;
}

__attribute__((noinline)) int udcdActivateBus(unsigned int productId, unsigned int policy, int bus)
{
	return udcdActivateBusImpl(productId, policy, bus);
}

static inline __attribute__((always_inline)) int udcdActivateIfEnabled(
	unsigned int productId, unsigned int policy, int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	SceKernelIntrStatus status;
	unsigned int enabled;

	status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
	enabled = state->activationEnabled;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, status);
	return enabled ? udcdActivateBusImpl(productId, policy, bus) : SCE_UDCD_ERROR_DRIVER_IN_PROGRESS;
}

int sceUdcdActivate(unsigned int productId)
{
	return udcdActivateIfEnabled(productId, 1, 2);
}

int SceUdcdForDriver_9119247B(unsigned int productId, unsigned int policy, int bus)
{
	if (bus != 1 && bus != 2)
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	return udcdActivateIfEnabled(productId, policy, bus);
}

/* Original name unknown. Restore MTP after its tracked process exits. */
int udcdProcessEvent(SceUID process, int event, ProcEventParam *param, void *common)
{
	struct udcdBusState *state = &udcdBuses[2];
	SceKernelIntrStatus status;
	unsigned int information;
	int result;

	switch (event) {
	case 0x200:
		if (process == state->mtpProcess && SceUdcdForDriver_C0CA5DDB("USB_MTP_Driver") == 1 &&
		    SceUdcdForDriver_C0CA5DDB("USBStor_Driver") != 2) {
			status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
			state->activationEnabled = 0;
			sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, status);
		}
		udcdProcessEventResult = -1;
		return 0;
	case 0x201:
		if (process == state->mtpProcess && SceUdcdForDriver_C0CA5DDB("USB_MTP_Driver") == 1 &&
		    SceUdcdForDriver_C0CA5DDB("USBStor_Driver") != 2) {
			result = SceUdcdForDriver_0F3595AE(2);
			if (result < 0) {
				udcdProcessEventResult = result;
				return 0;
			}
			udcdStartDriver("USBDeviceControllerDriver", 0, NULL, 2);
			udcdStartDriver("USB_MTP_Driver", 0, NULL, 2);
			information = state->pendingEventDetail;
			udcdActivateBus(0x4e4, state->busPowered, 2);
			state->pendingEventDetail = information;
			status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
			state->activationEnabled = 1;
			sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, status);
		}
		udcdProcessEventResult = 0;
		return 0;
	case 0x202:
		return udcdProcessEventResult;
	}
	return 0;
}

static inline __attribute__((always_inline)) int udcdChangeEndpointState(
	SceUdcdEndpoint *endpoint, int bus, int stall)
{
	struct udcdBusState *state = &udcdBuses[bus];
	SceKernelIntrStatus status;
	int number, result;

	status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
	if (endpoint) {
		number = endpoint->endpointNumber;
		if (number) {
			if (state->controllerState == UDCD_CONTROLLER_STARTED &&
			    state->cableState == SCE_UDCD_STATUS_CABLE_CONNECTED &&
			    state->connectionState != SCE_UDCD_STATUS_CONNECTION_SUSPENDED) {
				if (stall)
					UDCD_OPERATION(bus, stallEndpoint)(number, bus);
				else
					UDCD_OPERATION(bus, abortEndpoint)(number, bus);
				udcdCancelEndpointRequests(number, &status, bus);
				sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, status);
				result = 0;
			} else {
				sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, status);
				result = SCE_UDCD_ERROR_BUS_DRIVER_NOT_STARTED;
			}
		} else {
			sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, status);
			result = UDCD_ERROR_CHAINED_EP0;
		}
	} else {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, status);
		result = UDCD_ERROR_INVALID_ENDPOINT;
	}
	return result;
}

int SceUdcdForDriver_A35F3BAF(SceUdcdEndpoint *endpoint, int bus)
{
	int result;

	if (bus == 1 || bus == 2)
		result = udcdChangeEndpointState(endpoint, bus, 0);
	else
		result = SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	return result;
}

int SceUdcdForDriver_9B44DF29(SceUdcdEndpoint *endpoint, int bus)
{
	int result;

	if (bus == 1 || bus == 2)
		result = udcdChangeEndpointState(endpoint, bus, 1);
	else
		result = SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	return result;
}

int SceUdcdForDriver_9F53D64D(SceUdcdEndpoint *endpoint)
{
	return udcdChangeEndpointState(endpoint, 2, 0);
}

int SceUdcdForDriver_34079250(SceUdcdEndpoint *endpoint)
{
	return udcdChangeEndpointState(endpoint, 2, 1);
}

/* Original name unknown. Cancel all requests on the caller's endpoint. */
int SceUdcdForDriver_B1C2EA5A(SceUdcdEndpoint *endpoint, int bus)
{
	struct udcdBusState *state;
	SceKernelIntrStatus status;
	int result;

	if (bus != 1 && bus != 2)
		return SCE_UDCD_ERROR_ARGUMENT_EXCEEDED_LIMIT;
	if (!endpoint)
		return UDCD_ERROR_INVALID_ENDPOINT;
	state = &udcdBuses[bus];
	status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
	if (state->controllerState == UDCD_CONTROLLER_STARTED)
		result = udcdCancelEndpointRequests(endpoint->endpointNumber, &status, bus);
	else
		result = SCE_UDCD_ERROR_BUS_DRIVER_NOT_STARTED;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, status);
	return result;
}

/* Original name unknown. Answer GET_CONFIGURATION. */
int udcdGetConfigurationRequest(SceKernelIntrStatus *status, int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	int result;

	udcdInitializeControlTransfer(state);
	if (state->controlRequest.wLength != 1 || state->controlRequest.wValue ||
	    state->controlRequest.wIndex)
		return -1;
	state->controlTransfer.size = 1;
	state->controlTransfer.data = udcdControlResponse;
	udcdControlResponse[0] = state->connectionState == SCE_UDCD_STATUS_CONNECTION_ESTABLISHED;
	result = udcdQueueControlTransfer(status, bus);
	if (result < 0)
		return result;
	udcdBroadcastControlRequest(status, bus);
	return 0;
}

/* Original name unknown. Answer device/interface/endpoint GET_STATUS. */
int udcdGetStatusRequest(SceKernelIntrStatus *status, int bus)
{
	struct udcdBusState *state = &udcdBuses[bus];
	unsigned int recipient, attributes;
	int endpoint;
	int result;

	udcdInitializeControlTransfer(state);
	if (state->controlRequest.wValue || state->controlRequest.wLength != 2)
		return -1;
	state->controlTransfer.size = 2;
	if (state->connectionState == UDCD_CONNECTION_ADDRESSED && state->controlRequest.wIndex)
		return -1;
	recipient = state->controlRequest.bmRequestType & 0x1f;
	switch (recipient) {
	case 0:
		if (state->controlRequest.wIndex)
			return -1;
		udcdControlResponse[0] = 0;
		attributes = state->fullSpeedConfiguration->configDescriptors->bmAttributes;
		if (attributes & 0x40)
			udcdControlResponse[0] = 1;
		if (attributes & 0x20)
			udcdControlResponse[0] |= 2;
		break;
	case 1:
		if (!state->controlRequest.wIndex)
			return -1;
		udcdControlResponse[0] = 0;
		break;
	case 2:
		endpoint = state->controlRequest.wIndex & 0xf;
		if (endpoint) {
			if (endpoint > 7 || !state->endpoints[endpoint].endpoint)
				return -1;
			if (UDCD_OPERATION(bus, isEndpointStalled)(endpoint, bus))
				udcdControlResponse[0] = 1;
			else
				udcdControlResponse[0] = 0;
		} else {
			udcdControlResponse[0] = 0;
		}
		break;
	default:
		return -1;
	}
	state->controlTransfer.data = udcdControlResponse;
	udcdControlResponse[1] = 0;
	result = udcdQueueControlTransfer(status, bus);
	if (result < 0)
		return result;
	udcdBroadcastControlRequest(status, bus);
	return 0;
}
