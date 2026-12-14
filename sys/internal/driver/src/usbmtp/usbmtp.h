/*
 * SceUsbMtp private layouts. Sony's names are unknown except where the
 * USB and MTP specifications name a field.
 */
#pragma once
#include <stdint.h>
#include <kernel/sysmem/cpu.h>
#include <kernel/sysmem/sysclib.h>
#include <kernel/threadmgr_driver.h>
#include <kernel/sysmem/debug.h>
#include <kernel/error.h>
#include <kernel/sysmem/sysmem.h>
#include <driver/usbstor.h>
#include <driver/usbmtp.h>
#include <driver/udcd.h>

/* the generic MTP container on the bulk pipes */
typedef struct MtpContainer {
	unsigned length;
	uint16_t type;
	uint16_t code;
	unsigned transaction;
	unsigned params[5];
} MtpContainer;

/* an operation as mtpif passes it */
typedef struct MtpCommand {
	uint16_t code;
	uint16_t reserved;
	unsigned flags;
	unsigned transaction;
	unsigned params[5];
	unsigned count;
} MtpCommand;

typedef struct MtpEvent {
	uint16_t code;
	uint16_t reserved;
	unsigned flags;
	unsigned transaction;
	unsigned params[3];
	unsigned count;
} MtpEvent;

typedef struct MtpRequest {
	SceUdcdDeviceRequest request;
	uint8_t reserved[20];
} MtpRequest;

/* one speed's configuration, carved out of the memblock */
typedef struct MtpInterfaceDescriptors {
	SceUdcdInterfaceDescriptor descriptor[2];
} MtpInterfaceDescriptors;

typedef struct MtpEndpointDescriptors {
	SceUdcdEndpointDescriptor descriptor[4];
} MtpEndpointDescriptors;

typedef struct MtpDescriptors {
	SceUdcdConfigDescriptor config;
	SceUdcdInterfaceSettings settings;
	MtpInterfaceDescriptors interfaces;
	MtpEndpointDescriptors endpoints;
} MtpDescriptors;

/* Microsoft OS string descriptor ("MSFT100", vendor code 1) */
typedef struct MtpOsStringDescriptor {
	uint8_t bLength;
	uint8_t bDescriptorType;
	uint16_t qwSignature[7];
	uint8_t bMS_VendorCode;
	uint8_t bPad;
} MtpOsStringDescriptor;

/* Microsoft extended compatible ID descriptor: one "MTP" function */
typedef struct MtpCompatibleIdDescriptor {
	uint32_t dwLength;
	uint16_t bcdVersion;
	uint16_t wIndex;
	uint8_t bCount;
	uint8_t reservedHeader[7];
	uint8_t bFirstInterfaceNumber;
	uint8_t reservedInterface;	/* 1 */
	char compatibleID[8];
	char subCompatibleID[8];
	uint8_t reservedFunction[6];
} MtpCompatibleIdDescriptor;

_Static_assert(sizeof(MtpDescriptors) == 0x94, "MtpDescriptors size");
_Static_assert(sizeof(MtpOsStringDescriptor) == 18, "MtpOsStringDescriptor size");
_Static_assert(sizeof(MtpCompatibleIdDescriptor) == 40, "MtpCompatibleIdDescriptor size");
