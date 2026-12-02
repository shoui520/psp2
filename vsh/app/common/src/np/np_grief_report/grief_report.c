/*
 * grief_report.c: Exported SceNpGriefReport APIs (init/term, ticket helpers, context/transaction
 * lifecycle, and the six grief-report submission functions).
 */
#include "np_grief_report_internal.h"

static int s_griefLibInit = 0;

int SceNpGriefReport_7290BA53(const NpGriefAllocator *alloc)
{
	if (s_griefLibInit != 0)
		return 0;

	int ret = griefAllocInit(alloc);
	if (ret < 0)
		return ret;

	ret = griefCoreInit();
	if (ret < 0) {
		griefAllocTerm();
		return ret;
	}

	s_griefLibInit = 1;
	return 0;
}

int SceNpGriefReport_CC050129(void)
{
	griefCoreTerm();
	griefAllocTerm();
	s_griefLibInit = 0;
	return 0;
}

int SceNpGriefReport_B4EC968E(int *isInitOut)
{
	if (isInitOut != NULL)
		*isInitOut = s_griefLibInit;
	return 0;
}

int SceNpGriefReport_9F0E12B6(void)
{
	return SceNpManager_8D7981D4();
}

int SceNpGriefReport_972642AC(int reqId)
{
	return SceNpManager_80036A44(reqId);
}

int SceNpGriefReport_59A02CF0(int reqId, void *buf, SceSize *size)
{
	return SceNpManager_7CE94530(reqId, buf, size);
}

int SceNpGriefReport_5138980A(const SceNpId *npId)
{
	char env[20];

	if (npId == NULL)
		return NP_GRIEF_ERR_INVALID_ARGUMENT;
	if (griefCoreIsInit() != 1)
		return NP_GRIEF_ERR_NOT_INITIALIZED;

	griefClientCreate(npId);
	sceNpCommonGetNpEnviroment(env);
	return griefClientSetEnvAndCountry(npId, env, (const char *)npId + 22);
}

int SceNpGriefReport_8252852A(const SceNpId *npId)
{
	if (npId == NULL)
		return NP_GRIEF_ERR_INVALID_ARGUMENT;
	if (griefCoreIsInit() != 1)
		return NP_GRIEF_ERR_NOT_INITIALIZED;
	return griefTransCreate(npId, NP_GRIEF_TRANS_TYPE_REPORT, NULL);
}

int SceNpGriefReport_F06CA8C3(int transId)
{
	return griefTransAbort(transId);
}

int SceNpGriefReport_A020DDEE(const SceNpId *npId)
{
	if (npId == NULL)
		return NP_GRIEF_ERR_INVALID_ARGUMENT;
	return griefClientDestroy(npId);
}

int SceNpGriefReport_13C6B372(int transId)
{
	NpGriefTransaction *tx = NULL;
	int ret = griefTransLookup(transId, &tx);
	if (ret < 0)
		return NP_GRIEF_ERR_INVALID_ARGUMENT;
	if (tx == NULL)
		return ret;

	NpGriefSendState *state = tx->sendState;
	if (tx->aborted == 1 && state != NULL) {
		state->errorCode = NP_GRIEF_ERR_ABORTED;
		state->phase = 3;
	}
	return griefTransDestroy(transId);
}

int SceNpGriefReport_EC05EE9F(int transId, const void *ticket, SceSize ticketSize,
			      const SceNpId *ticketNpId, const NpGriefLegacyReportParam *param,
			      const void *attachData, SceSize attachSize, void *option)
{
	GriefBxceDocument *respDoc = NULL;
	NpGriefTransaction *tx = NULL;
	char *xml = NULL;
	SceSize sent = 0;
	NpGriefFqdnNode *fqdnList = NULL;
	int ret;

	if (ticket == NULL || param == NULL) {
		ret = NP_GRIEF_ERR_INSUFFICIENT_ARGUMENT;
		goto out;
	}
	if (option != NULL) {
		ret = NP_GRIEF_ERR_INVALID_ARGUMENT;
		goto out;
	}
	if (param->attachmentSize > NP_GRIEF_MAX_ATTACH_SIZE ||
	    (param->title != NULL && sceClibStrnlen(param->title, 0x7FFFFFFFu) > 0x37u) ||
	    (param->body != NULL && sceClibStrnlen(param->body, 0x7FFFFFFFu) > 0x601u)) {
		ret = NP_GRIEF_ERR_INVALID_ARGUMENT;
		goto out;
	}

	ret = griefTransLookup(transId, &tx);
	if (ret < 0)
		goto out;
	if (tx->reqType != NP_GRIEF_TRANS_TYPE_REPORT) {
		ret = NP_GRIEF_ERR_INVALID_TYPE;
		goto out;
	}

	NpGriefSendState *state = tx->sendState;
	if (state == NULL) {
		tx->sendState = (NpGriefSendState *)griefAlloc(sizeof(NpGriefSendState));
		if (tx->sendState == NULL) {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			goto out;
		}
		sceClibMemset(tx->sendState, 0, sizeof(NpGriefSendState));
		tx->sendState->phase = 0;
		tx->sendState->remainingAttach = (SceUInt64)param->attachmentSize;
		ret = griefTransTrackAlloc(tx, tx->sendState);
		state = tx->sendState;
		if (ret < 0) {
			griefFree(tx->sendState);
			tx->sendState = NULL;
			goto out;
		}
	}

	if (state->phase == 3) {
		ret = state->errorCode;
		goto out;
	}
	if (state->phase == 2) {
		ret = NP_GRIEF_ERR_ALREADY_COMPLETED;
		goto out;
	}

	if (state->phase == 0) {
		ret = griefGetFqdnList(transId, &fqdnList);
		if (ret < 0)
			goto out;
		if (fqdnList == NULL) {
			ret = NP_GRIEF_ERR_NO_SERVER_INFO;
			goto out;
		}

		ret = griefBuildLegacyReportXml(&xml, ticket, ticketSize, ticketNpId, param);
		if (ret < 0)
			goto out;
		if (xml == NULL) {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			goto out;
		}

		SceSize xmlLen = sceClibStrnlen(xml, 0x7FFFFFFFu);
		ret = griefOpenEndpointUrl(tx, 1u, fqdnList->fqdn, xmlLen);
		if (ret < 0)
			goto out;

		griefAddInfoLengthHeader(tx->httpReqId, sceClibStrnlen(xml, 0x7FFFFFFFu));
		sceClibStrncat(xml, "\r\n\r\n", sceClibStrnlen("\r\n\r\n", 0x7FFFFFFFu));
		sceHttpSetRequestContentLength(tx->httpReqId,
					       (SceULong64)param->attachmentSize +
					       (SceULong64)sceClibStrnlen(xml, 0x7FFFFFFFu));

		ret = griefSendHttpRequest(tx, xml, sceClibStrnlen(xml, 0x7FFFFFFFu), NULL);
		if (ret < 0)
			goto out;
		if (xml != NULL) {
			griefFree(xml);
			xml = NULL;
		}
		state->phase = 1;
	}

	if (state->phase == 1 && attachSize != 0 && state->remainingAttach != 0) {
		SceSize chunk = attachSize;
		if (state->remainingAttach < (SceUInt64)attachSize)
			chunk = (SceSize)state->remainingAttach;
		ret = griefSendHttpRequest(tx, attachData, chunk, &sent);
		if (ret < 0)
			goto out;
		if (sent != chunk) {
			ret = NP_GRIEF_ERR_HTTP_SERVER;
			goto out;
		}
		state->remainingAttach -= sent;
	}

	if (state->remainingAttach == 0) {
		ret = griefRecvAndParseWrapper(tx, &respDoc, 1, NULL);
		if (ret >= 0) {
			ret = griefCheckResultAttr(respDoc, "npgrief");
			if (ret >= 0) {
				griefCloseHttpRequest(tx);
				state->phase = 2;
				ret = 0;
			}
		}
	}

out:
	if (xml != NULL)
		griefFree(xml);
	return ret;
}

int SceNpGriefReport_63B2BD27(int transId, const void *ticket, SceSize ticketSize,
			      const SceNpId *ticketNpId, const NpGriefMsgReportParam *param,
			      const void *attachData, SceSize attachSize)
{
	GriefBxceDocument *respDoc = NULL;
	NpGriefTransaction *tx = NULL;
	char *xml = NULL;
	SceSize sent = 0;
	NpGriefFqdnNode *fqdnList = NULL;
	int ret;

	if (ticket == NULL || param == NULL) {
		ret = NP_GRIEF_ERR_INSUFFICIENT_ARGUMENT;
		goto out;
	}
	if (param->attachmentSize > NP_GRIEF_MAX_ATTACH_SIZE ||
	    (param->subject != NULL && sceClibStrnlen(param->subject, 0x7FFFFFFFu) > 0x401u) ||
	    (param->body != NULL && sceClibStrnlen(param->body, 0x7FFFFFFFu) > 0x212Du)) {
		ret = NP_GRIEF_ERR_INVALID_ARGUMENT;
		goto out;
	}

	ret = griefTransLookup(transId, &tx);
	if (ret < 0)
		goto out;
	if (tx->reqType != NP_GRIEF_TRANS_TYPE_REPORT) {
		ret = NP_GRIEF_ERR_INVALID_TYPE;
		goto out;
	}

	NpGriefSendState *state = tx->sendState;
	if (state == NULL) {
		tx->sendState = (NpGriefSendState *)griefAlloc(sizeof(NpGriefSendState));
		if (tx->sendState == NULL) {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			goto out;
		}
		sceClibMemset(tx->sendState, 0, sizeof(NpGriefSendState));
		tx->sendState->phase = 0;
		tx->sendState->remainingAttach = (SceUInt64)param->attachmentSize;
		ret = griefTransTrackAlloc(tx, tx->sendState);
		state = tx->sendState;
		if (ret < 0) {
			griefFree(tx->sendState);
			tx->sendState = NULL;
			goto out;
		}
	}

	if (state->phase == 3) {
		ret = state->errorCode;
		goto out;
	}
	if (state->phase == 2) {
		ret = NP_GRIEF_ERR_ALREADY_COMPLETED;
		goto out;
	}

	if (state->phase == 0) {
		ret = griefGetFqdnList(transId, &fqdnList);
		if (ret < 0)
			goto out;
		if (fqdnList == NULL) {
			ret = NP_GRIEF_ERR_NO_SERVER_INFO;
			goto out;
		}

		ret = griefBuildMsgReportXml(&xml, ticket, ticketSize, ticketNpId, param);
		if (ret < 0)
			goto out;
		if (xml == NULL) {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			goto out;
		}

		SceSize xmlLen = sceClibStrnlen(xml, 0x7FFFFFFFu);
		ret = griefOpenEndpointUrl(tx, 1u, fqdnList->fqdn, xmlLen);
		if (ret < 0)
			goto out;

		griefAddInfoLengthHeader(tx->httpReqId, sceClibStrnlen(xml, 0x7FFFFFFFu));
		sceClibStrncat(xml, "\r\n\r\n", sceClibStrnlen("\r\n\r\n", 0x7FFFFFFFu));
		sceHttpSetRequestContentLength(tx->httpReqId,
					       (SceULong64)param->attachmentSize +
					       (SceULong64)sceClibStrnlen(xml, 0x7FFFFFFFu));

		ret = griefSendHttpRequest(tx, xml, sceClibStrnlen(xml, 0x7FFFFFFFu), NULL);
		if (ret < 0)
			goto out;
		if (xml != NULL) {
			griefFree(xml);
			xml = NULL;
		}
		state->phase = 1;
	}

	if (state->phase == 1 && attachSize != 0 && state->remainingAttach != 0) {
		SceSize chunk = attachSize;
		if (state->remainingAttach < (SceUInt64)attachSize)
			chunk = (SceSize)state->remainingAttach;
		ret = griefSendHttpRequest(tx, attachData, chunk, &sent);
		if (ret < 0)
			goto out;
		if (sent != chunk) {
			ret = NP_GRIEF_ERR_HTTP_SERVER;
			goto out;
		}
		state->remainingAttach -= sent;
	}

	if (state->remainingAttach == 0) {
		ret = griefRecvAndParseWrapper(tx, &respDoc, 1, NULL);
		if (ret >= 0) {
			ret = griefCheckResultAttr(respDoc, "npgrief");
			if (ret >= 0) {
				griefCloseHttpRequest(tx);
				state->phase = 2;
				ret = 0;
			}
		}
	}

out:
	if (xml != NULL)
		griefFree(xml);
	return ret;
}

int SceNpGriefReport_D870A755(int transId, const void *ticket, SceSize ticketSize,
			      const SceNpId *ticketNpId, const NpGriefInvitationReportParam *param,
			      const void *attachData, SceSize attachSize)
{
	GriefBxceDocument *respDoc = NULL;
	NpGriefTransaction *tx = NULL;
	char *xml = NULL;
	SceSize sent = 0;
	NpGriefFqdnNode *fqdnList = NULL;
	int ret;

	if (ticket == NULL || param == NULL) {
		ret = NP_GRIEF_ERR_INSUFFICIENT_ARGUMENT;
		goto out;
	}
	if (param->attachmentSize > NP_GRIEF_MAX_ATTACH_SIZE ||
	    (param->message != NULL && sceClibStrnlen(param->message, 0x7FFFFFFFu) > 0x801u)) {
		ret = NP_GRIEF_ERR_INVALID_ARGUMENT;
		goto out;
	}

	ret = griefTransLookup(transId, &tx);
	if (ret < 0)
		goto out;
	if (tx->reqType != NP_GRIEF_TRANS_TYPE_REPORT) {
		ret = NP_GRIEF_ERR_INVALID_TYPE;
		goto out;
	}

	NpGriefSendState *state = tx->sendState;
	if (state == NULL) {
		tx->sendState = (NpGriefSendState *)griefAlloc(sizeof(NpGriefSendState));
		if (tx->sendState == NULL) {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			goto out;
		}
		sceClibMemset(tx->sendState, 0, sizeof(NpGriefSendState));
		tx->sendState->phase = 0;
		tx->sendState->remainingAttach = (SceUInt64)param->attachmentSize;
		ret = griefTransTrackAlloc(tx, tx->sendState);
		state = tx->sendState;
		if (ret < 0) {
			griefFree(tx->sendState);
			tx->sendState = NULL;
			goto out;
		}
	}

	if (state->phase == 3) {
		ret = state->errorCode;
		goto out;
	}
	if (state->phase == 2) {
		ret = NP_GRIEF_ERR_ALREADY_COMPLETED;
		goto out;
	}

	if (state->phase == 0) {
		ret = griefGetFqdnList(transId, &fqdnList);
		if (ret < 0)
			goto out;
		if (fqdnList == NULL) {
			ret = NP_GRIEF_ERR_NO_SERVER_INFO;
			goto out;
		}

		ret = griefBuildInvitationReportXml(&xml, ticket, ticketSize, ticketNpId, param);
		if (ret < 0)
			goto out;
		if (xml == NULL) {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			goto out;
		}

		SceSize xmlLen = sceClibStrnlen(xml, 0x7FFFFFFFu);
		ret = griefOpenEndpointUrl(tx, 1u, fqdnList->fqdn, xmlLen);
		if (ret < 0)
			goto out;

		griefAddInfoLengthHeader(tx->httpReqId, sceClibStrnlen(xml, 0x7FFFFFFFu));
		sceClibStrncat(xml, "\r\n\r\n", sceClibStrnlen("\r\n\r\n", 0x7FFFFFFFu));
		sceHttpSetRequestContentLength(tx->httpReqId,
					       (SceULong64)param->attachmentSize +
					       (SceULong64)sceClibStrnlen(xml, 0x7FFFFFFFu));

		ret = griefSendHttpRequest(tx, xml, sceClibStrnlen(xml, 0x7FFFFFFFu), NULL);
		if (ret < 0)
			goto out;
		if (xml != NULL) {
			griefFree(xml);
			xml = NULL;
		}
		state->phase = 1;
	}

	if (state->phase == 1 && attachSize != 0 && state->remainingAttach != 0) {
		SceSize chunk = attachSize;
		if (state->remainingAttach < (SceUInt64)attachSize)
			chunk = (SceSize)state->remainingAttach;
		ret = griefSendHttpRequest(tx, attachData, chunk, &sent);
		if (ret < 0)
			goto out;
		if (sent != chunk) {
			ret = NP_GRIEF_ERR_HTTP_SERVER;
			goto out;
		}
		state->remainingAttach -= sent;
	}

	if (state->remainingAttach == 0) {
		ret = griefRecvAndParseWrapper(tx, &respDoc, 1, NULL);
		if (ret >= 0) {
			ret = griefCheckResultAttr(respDoc, "npgrief");
			if (ret >= 0) {
				griefCloseHttpRequest(tx);
				state->phase = 2;
				ret = 0;
			}
		}
	}

out:
	if (xml != NULL)
		griefFree(xml);
	return ret;
}

int SceNpGriefReport_7BBB809B(int transId, const void *ticket, SceSize ticketSize,
			      const SceNpId *ticketNpId, const NpGriefGameAlertReportParam *param,
			      const void *attachData, SceSize attachSize)
{
	GriefBxceDocument *respDoc = NULL;
	NpGriefTransaction *tx = NULL;
	char *xml = NULL;
	SceSize sent = 0;
	NpGriefFqdnNode *fqdnList = NULL;
	int ret;

	if (ticket == NULL || param == NULL) {
		ret = NP_GRIEF_ERR_INSUFFICIENT_ARGUMENT;
		goto out;
	}
	if (param->attachmentSize > NP_GRIEF_MAX_ATTACH_SIZE ||
	    (param->subject != NULL && sceClibStrnlen(param->subject, 0x7FFFFFFFu) > 0x101u) ||
	    (param->message != NULL && sceClibStrnlen(param->message, 0x7FFFFFFFu) > 0x801u)) {
		ret = NP_GRIEF_ERR_INVALID_ARGUMENT;
		goto out;
	}

	ret = griefTransLookup(transId, &tx);
	if (ret < 0)
		goto out;
	if (tx->reqType != NP_GRIEF_TRANS_TYPE_REPORT) {
		ret = NP_GRIEF_ERR_INVALID_TYPE;
		goto out;
	}

	NpGriefSendState *state = tx->sendState;
	if (state == NULL) {
		tx->sendState = (NpGriefSendState *)griefAlloc(sizeof(NpGriefSendState));
		if (tx->sendState == NULL) {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			goto out;
		}
		sceClibMemset(tx->sendState, 0, sizeof(NpGriefSendState));
		tx->sendState->phase = 0;
		tx->sendState->remainingAttach = (SceUInt64)param->attachmentSize;
		ret = griefTransTrackAlloc(tx, tx->sendState);
		state = tx->sendState;
		if (ret < 0) {
			griefFree(tx->sendState);
			tx->sendState = NULL;
			goto out;
		}
	}

	if (state->phase == 3) {
		ret = state->errorCode;
		goto out;
	}
	if (state->phase == 2) {
		ret = NP_GRIEF_ERR_ALREADY_COMPLETED;
		goto out;
	}

	if (state->phase == 0) {
		ret = griefGetFqdnList(transId, &fqdnList);
		if (ret < 0)
			goto out;
		if (fqdnList == NULL) {
			ret = NP_GRIEF_ERR_NO_SERVER_INFO;
			goto out;
		}

		ret = griefBuildGameAlertReportXml(&xml, ticket, ticketSize, ticketNpId, param);
		if (ret < 0)
			goto out;
		if (xml == NULL) {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			goto out;
		}

		SceSize xmlLen = sceClibStrnlen(xml, 0x7FFFFFFFu);
		ret = griefOpenEndpointUrl(tx, 1u, fqdnList->fqdn, xmlLen);
		if (ret < 0)
			goto out;

		griefAddInfoLengthHeader(tx->httpReqId, sceClibStrnlen(xml, 0x7FFFFFFFu));
		sceClibStrncat(xml, "\r\n\r\n", sceClibStrnlen("\r\n\r\n", 0x7FFFFFFFu));
		sceHttpSetRequestContentLength(tx->httpReqId,
					       (SceULong64)param->attachmentSize +
					       (SceULong64)sceClibStrnlen(xml, 0x7FFFFFFFu));

		ret = griefSendHttpRequest(tx, xml, sceClibStrnlen(xml, 0x7FFFFFFFu), NULL);
		if (ret < 0)
			goto out;
		if (xml != NULL) {
			griefFree(xml);
			xml = NULL;
		}
		state->phase = 1;
	}

	if (state->phase == 1 && attachSize != 0 && state->remainingAttach != 0) {
		SceSize chunk = attachSize;
		if (state->remainingAttach < (SceUInt64)attachSize)
			chunk = (SceSize)state->remainingAttach;
		ret = griefSendHttpRequest(tx, attachData, chunk, &sent);
		if (ret < 0)
			goto out;
		if (sent != chunk) {
			ret = NP_GRIEF_ERR_HTTP_SERVER;
			goto out;
		}
		state->remainingAttach -= sent;
	}

	if (state->remainingAttach == 0) {
		ret = griefRecvAndParseWrapper(tx, &respDoc, 1, NULL);
		if (ret >= 0) {
			ret = griefCheckResultAttr(respDoc, "npgrief");
			if (ret >= 0) {
				griefCloseHttpRequest(tx);
				state->phase = 2;
				ret = 0;
			}
		}
	}

out:
	if (xml != NULL)
		griefFree(xml);
	return ret;
}

int SceNpGriefReport_2C6703F6(int transId, const void *ticket, SceSize ticketSize,
			      const SceNpId *ticketNpId, const NpGriefActivityReportParam *param,
			      const void *attachData, SceSize attachSize)
{
	GriefBxceDocument *respDoc = NULL;
	NpGriefTransaction *tx = NULL;
	char *xml = NULL;
	SceSize sent = 0;
	NpGriefFqdnNode *fqdnList = NULL;
	int ret;

	if (ticket == NULL || param == NULL) {
		ret = NP_GRIEF_ERR_INSUFFICIENT_ARGUMENT;
		goto out;
	}
	if (param->attachmentSize > NP_GRIEF_MAX_ATTACH_SIZE ||
	    (param->comment != NULL && sceClibStrnlen(param->comment, 0x7FFFFFFFu) > 0x401u) ||
	    (param->thread != NULL && sceClibStrnlen(param->thread, 0x7FFFFFFFu) > 0x4001u)) {
		ret = NP_GRIEF_ERR_INVALID_ARGUMENT;
		goto out;
	}

	ret = griefTransLookup(transId, &tx);
	if (ret < 0)
		goto out;
	if (tx->reqType != NP_GRIEF_TRANS_TYPE_REPORT) {
		ret = NP_GRIEF_ERR_INVALID_TYPE;
		goto out;
	}

	NpGriefSendState *state = tx->sendState;
	if (state == NULL) {
		tx->sendState = (NpGriefSendState *)griefAlloc(sizeof(NpGriefSendState));
		if (tx->sendState == NULL) {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			goto out;
		}
		sceClibMemset(tx->sendState, 0, sizeof(NpGriefSendState));
		tx->sendState->phase = 0;
		tx->sendState->remainingAttach = (SceUInt64)param->attachmentSize;
		ret = griefTransTrackAlloc(tx, tx->sendState);
		state = tx->sendState;
		if (ret < 0) {
			griefFree(tx->sendState);
			tx->sendState = NULL;
			goto out;
		}
	}

	if (state->phase == 3) {
		ret = state->errorCode;
		goto out;
	}
	if (state->phase == 2) {
		ret = NP_GRIEF_ERR_ALREADY_COMPLETED;
		goto out;
	}

	if (state->phase == 0) {
		ret = griefGetFqdnList(transId, &fqdnList);
		if (ret < 0)
			goto out;
		if (fqdnList == NULL) {
			ret = NP_GRIEF_ERR_NO_SERVER_INFO;
			goto out;
		}

		ret = griefBuildActivityReportXml(&xml, ticket, ticketSize, ticketNpId, param);
		if (ret < 0)
			goto out;
		if (xml == NULL) {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			goto out;
		}

		SceSize xmlLen = sceClibStrnlen(xml, 0x7FFFFFFFu);
		ret = griefOpenEndpointUrl(tx, 1u, fqdnList->fqdn, xmlLen);
		if (ret < 0)
			goto out;

		griefAddInfoLengthHeader(tx->httpReqId, sceClibStrnlen(xml, 0x7FFFFFFFu));
		sceClibStrncat(xml, "\r\n\r\n", sceClibStrnlen("\r\n\r\n", 0x7FFFFFFFu));
		sceHttpSetRequestContentLength(tx->httpReqId,
					       (SceULong64)param->attachmentSize +
					       (SceULong64)sceClibStrnlen(xml, 0x7FFFFFFFu));

		ret = griefSendHttpRequest(tx, xml, sceClibStrnlen(xml, 0x7FFFFFFFu), NULL);
		if (ret < 0)
			goto out;
		if (xml != NULL) {
			griefFree(xml);
			xml = NULL;
		}
		state->phase = 1;
	}

	if (state->phase == 1 && attachSize != 0 && state->remainingAttach != 0) {
		SceSize chunk = attachSize;
		if (state->remainingAttach < (SceUInt64)attachSize)
			chunk = (SceSize)state->remainingAttach;
		ret = griefSendHttpRequest(tx, attachData, chunk, &sent);
		if (ret < 0)
			goto out;
		if (sent != chunk) {
			ret = NP_GRIEF_ERR_HTTP_SERVER;
			goto out;
		}
		state->remainingAttach -= sent;
	}

	if (state->remainingAttach == 0) {
		ret = griefRecvAndParseWrapper(tx, &respDoc, 1, NULL);
		if (ret >= 0) {
			ret = griefCheckResultAttr(respDoc, "npgrief");
			if (ret >= 0) {
				griefCloseHttpRequest(tx);
				state->phase = 2;
				ret = 0;
			}
		}
	}

out:
	if (xml != NULL)
		griefFree(xml);
	return ret;
}

int SceNpGriefReport_0A533A46(int transId, const void *ticket, SceSize ticketSize,
			      const SceNpId *ticketNpId, const NpGriefSimpleReportParam *param)
{
	GriefBxceDocument *respDoc = NULL;
	NpGriefTransaction *tx = NULL;
	char *xml = NULL;
	NpGriefFqdnNode *fqdnList = NULL;
	int ret;

	if (ticket == NULL || param == NULL) {
		ret = NP_GRIEF_ERR_INSUFFICIENT_ARGUMENT;
		goto out;
	}
	if (param->message != NULL && sceClibStrnlen(param->message, 0x7FFFFFFFu) > 0x801u) {
		ret = NP_GRIEF_ERR_INVALID_ARGUMENT;
		goto out;
	}

	ret = griefTransLookup(transId, &tx);
	if (ret < 0)
		goto out;
	if (tx->reqType != NP_GRIEF_TRANS_TYPE_REPORT) {
		ret = NP_GRIEF_ERR_INVALID_TYPE;
		goto out;
	}

	NpGriefSendState *state = tx->sendState;
	if (state == NULL) {
		tx->sendState = (NpGriefSendState *)griefAlloc(sizeof(NpGriefSendState));
		if (tx->sendState == NULL) {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			goto out;
		}
		sceClibMemset(tx->sendState, 0, sizeof(NpGriefSendState));
		tx->sendState->phase = 0;
		tx->sendState->remainingAttach = (SceUInt64)param->attachmentSize;
		ret = griefTransTrackAlloc(tx, tx->sendState);
		state = tx->sendState;
		if (ret < 0) {
			griefFree(tx->sendState);
			tx->sendState = NULL;
			goto out;
		}
	}

	if (state->phase == 3) {
		ret = state->errorCode;
		goto out;
	}
	if (state->phase == 2) {
		ret = NP_GRIEF_ERR_ALREADY_COMPLETED;
		goto out;
	}

	if (state->phase == 0) {
		ret = griefGetFqdnList(transId, &fqdnList);
		if (ret < 0)
			goto out;
		if (fqdnList == NULL) {
			ret = NP_GRIEF_ERR_NO_SERVER_INFO;
			goto out;
		}

		ret = griefBuildSimpleReportXml(&xml, ticket, ticketSize, ticketNpId, param);
		if (ret < 0)
			goto out;
		if (xml == NULL) {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			goto out;
		}

		SceSize xmlLen = sceClibStrnlen(xml, 0x7FFFFFFFu);
		ret = griefOpenEndpointUrl(tx, 1u, fqdnList->fqdn, xmlLen);
		if (ret < 0)
			goto out;

		griefAddInfoLengthHeader(tx->httpReqId, sceClibStrnlen(xml, 0x7FFFFFFFu));
		sceClibStrncat(xml, "\r\n\r\n", sceClibStrnlen("\r\n\r\n", 0x7FFFFFFFu));
		sceHttpSetRequestContentLength(tx->httpReqId,
					       (SceULong64)param->attachmentSize +
					       (SceULong64)sceClibStrnlen(xml, 0x7FFFFFFFu));

		ret = griefSendHttpRequest(tx, xml, sceClibStrnlen(xml, 0x7FFFFFFFu), NULL);
		if (ret < 0)
			goto out;
		if (xml != NULL) {
			griefFree(xml);
			xml = NULL;
		}
		state->phase = 1;
	}

	if (state->remainingAttach == 0) {
		ret = griefRecvAndParseWrapper(tx, &respDoc, 1, NULL);
		if (ret >= 0) {
			ret = griefCheckResultAttr(respDoc, "npgrief");
			if (ret >= 0) {
				griefCloseHttpRequest(tx);
				state->phase = 2;
				ret = 0;
			}
		}
	}

out:
	if (xml != NULL)
		griefFree(xml);
	return ret;
}

int SceNpGriefReport_2D2D1B9B(void)
{
	return 0;
}
