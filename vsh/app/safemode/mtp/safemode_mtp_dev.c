/*
 * safemode_mtp_dev.c: SafeMode's USB-only MTP device layer (0x811d35a0..0x811d3a6c),
 * calling SceMtpIf directly without netmtp or usbCharge.
 */
#include <stddef.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <driver/udcd_user.h>
#include <driver/mtpif.h>
#include "mtp_internal.h"

#define MTP_DEV_USB_CONNECT_TIMEOUT	10000000

static struct {
	const void *port;
	int ifType;
	int hasHost;
	int reserved;
	MtpNetHost host;
	int connectTimeout;
	int pad;
} s_dev;

void mtpDevInitialize(void)
{
	mtpUtilMemset(&s_dev, 0, sizeof(s_dev));
}

void mtpDevTerminate(void)
{
	mtpUtilMemset(&s_dev, 0, sizeof(s_dev));
}

int mtpDevStart(int ifType, const MtpNetHost *host)
{
	const void *port;
	int ret;

	if (ifType != MTP_IF_TYPE_USB && ifType != MTP_IF_TYPE_NET) {
		MTP_ERR("DEVICE:", 113, "unsupported interface %d\n", ifType);
		return SCE_MTP_ERROR_NOT_SUPPORTED;
	}
	if (ifType == MTP_IF_TYPE_USB && !mtpUtilIsUsbAvailable()) {
		MTP_ERR("DEVICE:", 118, "MTP_IF_TYPE_USB is not supported\n");
		return SCE_MTP_ERROR_NOT_SUPPORTED;
	}
	if (ifType == MTP_IF_TYPE_NET) {
		MTP_ERR("DEVICE:", 124, "MTP_IF_TYPE_TCPIP is not supported\n");
		return SCE_MTP_ERROR_NOT_SUPPORTED;
	}
	if (s_dev.ifType == ifType) {
		MTP_ERR("DEVICE:", 130, "device type = %d is already started\n", ifType);
		return SCE_MTP_ERROR_ALREADY;
	}
	port = sceMtpIfGetPort(ifType == MTP_IF_TYPE_USB ? 1 : 0);
	if (port == NULL) {
		MTP_ERR("DEVICE:", 156, "unable to hook I/F\n");
		return SCE_MTP_ERROR_DEVICE;
	}
	ret = sceMtpIfStartPort(port);
	if (ret < 0) {
		MTP_ERR("DEVICE:", 163, "unable to connect interface with MTP device=0x%x\n", ret);
		return SCE_MTP_ERROR_DEVICE;
	}
	mtpDriverClearLastError();
	s_dev.port = port;
	s_dev.ifType = ifType;
	(void)host;
	return 0;
}

int mtpDevStop(void)
{
	int ret = sceMtpIfStopPort(s_dev.port);
	if (ret < 0) {
		MTP_ERR("DEVICE:", 213, "unable to stop MTP I/F 0x%x\n", ret);
		return SCE_MTP_ERROR_NOT_INITIALIZED;
	}
	s_dev.port = NULL;
	s_dev.ifType = 0;
	return 0;
}

int mtpDevGetIfType(void)
{
	return s_dev.ifType;
}

int mtpDevWaitConnect(int *found, int *reason)
{
	SceUdcdWaitParam wait;
	int connected = 0;
	int ret;

	*found = 0;
	*reason = 1;
	if (s_dev.ifType == MTP_IF_TYPE_USB) {
		if (!mtpUsbMonitorIsCableConnected()) {
			*reason = 15;
		} else {
			mtpUtilMemset(&wait, 0, sizeof(wait));
			wait.status = SCE_UDCD_STATUS_ACTIVATED;
			wait.driverName = "USB_MTP_Driver";
			ret = sceUdcdWaitState(&wait, MTP_DEV_USB_CONNECT_TIMEOUT);
			if (ret < 0) {
				mtpDriverPostError(ret);
				if (!mtpUsbMonitorIsCableConnected())
					*reason = 15;
			} else {
				connected = 1;
			}
		}
	}
	s_dev.connectTimeout = 0;
	return connected;
}

int mtpDevIfWaitConnect(SceUInt32 timeout)
{
	return sceMtpIfWaitConnect(s_dev.port, timeout);
}

int mtpDevIfIsConnected(void)
{
	return sceMtpIfIsConnected(s_dev.port);
}

int mtpDevIfChangePhase(int phase)
{
	return sceMtpIfChangePhase(s_dev.port, phase);
}

int mtpDevIfRecvCommand(MtpOperation *operation)
{
	return sceMtpIfRecvCommand(s_dev.port, operation);
}

int mtpDevIfSendResponse(const void *response)
{
	return sceMtpIfSendResponse(s_dev.port, response);
}

int mtpDevIfSendData(SceUInt32 transactionId, const void *data, SceSize size,
		     SceUInt64 totalSize)
{
	return MtpIfSendData(s_dev.port, transactionId, data, size, totalSize);
}

int mtpDevIfRecvData(SceUInt32 transactionId, void *data, SceSize size, SceUInt64 *totalSize)
{
	return MtpIfRecvData(s_dev.port, transactionId, data, size, totalSize);
}

int mtpDevDriverSendData(SceUInt32 transactionId, const void *data, SceSize size,
			 SceUInt64 totalSize)
{
	return mtpDriverSendData(s_dev.port, s_dev.ifType, transactionId, data, size, totalSize);
}

int mtpDevDriverRecvData(SceUInt32 transactionId, void *data, SceSize size,
			 SceUInt64 *totalSize)
{
	return mtpDriverRecvData(s_dev.port, s_dev.ifType, transactionId, data, size, totalSize);
}

int mtpDevIfSendEvent(const MtpOperation *command, const void *event)
{
	return mtpDriverSendEvent(s_dev.port, command, event);
}

int mtpDevDriverHandleErrorResponse(const MtpOperation *operation, MtpOperation *response,
				    SceUInt32 value, int code, int send)
{
	return mtpDriverHandleErrorResponse(s_dev.port, operation, response, value, code, send);
}

int mtpDevIfReset(void)
{
	return sceMtpIfReset(s_dev.port);
}

int mtpDevStopStartPort(void)
{
	int ret = sceMtpIfStopPort(s_dev.port);
	if (ret < 0) {
		MTP_ERR("DEVICE:", 419, "MtpIfStopPort failed: 0x%x\n", ret);
		return ret;
	}
	ret = sceMtpIfStartPort(s_dev.port);
	if (ret < 0)
		MTP_ERR("DEVICE:", 423, "MtpIfStartPort failed: 0x%x\n", ret);
	return ret;
}

int mtpDevIfCancelTransfer(void)
{
	return sceMtpIfCancelTransfer(s_dev.port);
}

const void *mtpDevGetPort(void)
{
	return s_dev.port;
}
