/*
 * safemode_mtp_safe.cpp: SafeMode's MTP entry points (sceMtpStartSafeMode /
 * sceMtpStopSafeMode), the "SAFE:" 14-command responder handler, SafeMode's
 * storage no-op stubs, and SafeMode's mtp_mini HTTP/cancel/status API.
 */
#include <stddef.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/string.h>
#include <common/shared_ptr.h>
#include "libmtp.h"
#include "mtp_internal.h"

#define MTP_OPERATION_EXPORT_OBJECT	0xC107
#define MTP_CONTEXT_KIND_DATA		1

extern "C" {

int mtpCoreStartSafeMode(int ifType, const MtpNetHost *host, MtpCommandHandler handler);

static int _commandHandler(MtpOperation *command, MtpOperation *response)
{
	mtpUtilSetMtpResponse(MTP_RESPONSE_OK, 0, NULL, command, response);

	switch (command->code) {
	case 0x1001:
		return mtpCmdGetDeviceInfo(command, response);
	case 0x1002:
		return mtpCmdOpenSession(command, response);
	case 0x1003:
		return mtpCmdCloseSession(command, response);
	default:
		break;
	}

	if (mtpCoreHasPendingOperation() == 0) {
		mtpUtilSetMtpResponse(MTP_RESPONSE_SESSION_NOT_OPEN, 0, NULL, command, response);
		MTP_ERR("SAFE:", 76, "SessionOpened\n");
		return -2;
	}

	if (command->code != 0x100D && command->code != 0x940D) {
		mtpCoreSetObjectTransferIsFile(0);
		mtpCoreSetObjectTransferHandle(0);
	}

	switch (command->code) {
	case 0x1014:
		return mtpCmdGetDevicePropDesc(command, response);
	case 0x9511:
		return mtpCmdGetVitaInformation(command, response);
	case 0x9518:
		return mtpCmdReportResult(command, response);
	case 0x951C:
		return mtpCmdSendInitiatorInfo(command, response);
	case 0x951F:
		return mtpCmdHttpGetUrl(command, response);
	case 0x9520:
		return mtpCmdHttpSendData(command, response);
	case 0x9529:
		return mtpCmdHttpSendProperty(command, response);
	case 0x952A:
		return mtpCmdSendHostStatus(command, response);
	case 0x9538:
		return mtpCmdKeepAlive(command, response);
	case 0x953B:
		return mtpCmdGetCapabilityInfo(command, response);
	case 0x953C:
		return mtpCmdSendCapabilityInfo(command, response);
	default:
		MTP_ERR("SAFE:", 113, "not supported operation=%0xx", command->code);
		mtpUtilSetMtpResponse(MTP_RESPONSE_OPERATION_NOT_SUPPORTED, 0, NULL,
				      command, response);
		return -2;
	}
}

int sceMtpStartSafeMode(int ifType, const MtpNetHost *host, MtpSpecIniCallback iniCallback,
			int run)
{
	(void)iniCallback;
	(void)run;
	return mtpCoreStartSafeMode(ifType, host, _commandHandler);
}

int sceMtpStopSafeMode(void)
{
	return mtpCoreStop();
}

/* SafeMode has no MTP storage filesystem: storage lifecycle hooks are no-ops. */
int mtpStrgReset(void)
{
	return 0;
}

int mtpStrgInitialize(void)
{
	return 0;
}

int mtpStrgUninitialize(void)
{
	return 0;
}

/* SafeMode's mtp_mini API (0x811d4e72..0x811d5200). */
int mtpIfEndCommon(SceUInt32 contextId, void *result, const char *name)
{
	(void)name;
	MtpContext *context = NULL;
	int ret = mtpContextGet(contextId, 0, &context);
	if (ret < 0) {
		MTP_ERR("MINI:", 92, "GetContext %u failed: 0x%x\n", contextId, ret);
		return ret;
	}
	ret = mtpContextWaitResult(context, result);
	if (ret < 0 && ret != SCE_MTP_ERROR_CANCELED)
		mtpTaskQueueCancel(context);
	mtpContextDelete(context);
	return ret;
}

int sceMtpBeginHttpGetDataWithUrl(const char *url, int arg, SceUInt64 offset,
				  SceUInt32 *contextId)
{
	if (contextId == NULL)
		return SCE_MTP_ERROR_INVALID_ARGUMENT;

	MtpContext *context = NULL;
	int ret = mtpStatusCheck(0);
	if (ret < 0)
		return ret;
	ret = mtpContextCreate(MTP_CONTEXT_KIND_DATA, &context, MTP_OPERATION_HTTP_GET_DATA);
	if (ret < 0)
		return ret;
	context->checkVersion = 0;
	ret = mtpContextHttpGetData(context, url, arg, offset);
	if (ret < 0) {
		mtpContextDelete(context);
		return ret;
	}
	*contextId = context->id;
	return ret;
}

int SceLibMtp_520D2696(SceUInt32 contextId)
{
	return mtpIfEndCommon(contextId, NULL, NULL);
}

int SceLibMtp_CA704934(SceUInt32 contextId, void *data, SceSize size, SceSize *received,
		       SceUInt64 *totalSize)
{
	if (received == NULL || totalSize == NULL)
		return SCE_MTP_ERROR_INVALID_ARGUMENT;
	MtpContext *context = NULL;
	int ret = mtpContextGet(contextId, 1, &context);
	if (ret < 0)
		return ret;
	ret = mtpContextRecvData(context, data, size, received, totalSize);
	mtpContextPutContext(context, 0);
	return ret;
}

int sceMtpSetResponse(SceUInt32 contextId, int result)
{
	MtpContext *context = NULL;
	int ret = mtpContextGet(contextId, 1, &context);
	if (ret < 0)
		return ret;
	ret = mtpContextNotifyResultResponse(context, result);
	mtpContextPutContext(context, 0);
	return ret;
}

int sceMtpGetHostInfo(MtpStatus *status)
{
	mtpStatusGet(status);
	return 0;
}

static inline void _cancelTransaction(void)
{
	MtpEvent event;
	mtpUtilMemset(&event, 0, sizeof(event));
	event.code = MTP_EVENT_CANCEL_TRANSACTION;
	event.numParams = 0;
	int ret = mtpCoreSendEvent(&event);
	if (ret < 0)
		MTP_ERR("MINI:", 66, "mtpCoreSendEvent failed: 0x%x\n", ret);
}

int sceMtpCancelExecution(SceUInt32 contextId)
{
	MtpContext *cancel = NULL;
	MtpContext *context = NULL;

	if (mtpContextGet(contextId, 0, &context) == 0 &&
	    context->opcode == MTP_OPERATION_EXPORT_OBJECT) {
		mtpContextPauseSource(context->pauseData[0]);
		mtpContextPauseTarget(context->pauseData[1]);
		mtpContextSetPauseContextData(contextId);
	}
	int ret = mtpContextCancelById(contextId);
	if (ret < 0)
		return ret;
	_cancelTransaction();
	ret = mtpContextCreateCancel(&cancel, MTP_OPERATION_CANCEL);
	if (ret < 0)
		return ret;
	paf::common::SharedPtr<MtpContext> held(cancel);
	ret = mtpContextCancel(cancel, contextId);
	mtpContextRegister(held);
	mtpContextDelete(cancel);
	return ret;
}

} // extern "C"
