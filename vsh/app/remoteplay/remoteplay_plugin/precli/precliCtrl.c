/* The PREMO client's control requests. */
#include <std/stdio.h>
#include <std/string.h>
#include "precli.h"
#include "precliHttp.h"

int precliCtrlInit(PrecliCtrl *ctrl, const PrecliConfig *config)
{
	sce_paf_memset(ctrl, 0, sizeof(*ctrl));
	ctrl->config = config;
	return SaQueueInit(&ctrl->queue, "SceRemotePlayPrecliCtrlQue", sizeof(PrecliCtrlRequest), 10);
}

void precliCtrlAbort(PrecliCtrl *ctrl)
{
	PrecliCtrlRequest request;

	request.type = PRECLI_CTRL_FINISH;
	SaQueuePush(&ctrl->queue, &request, 0);
	SaSocketAbort(&ctrl->sock);
}

void precliCtrlTerm(PrecliCtrl *ctrl)
{
	precliCtrlAbort(ctrl);
	SaQueueTerm(&ctrl->queue);
}

static inline int SendRequest(PrecliCtrl *ctrl, const PrecliCtrlRequest *request, char withAuth)
{
	const PrecliInfo *info = &ctrl->config->info;
	int size;

	if (request->type == PRECLI_CTRL_AV_START) {
		uint16_t videoPort;
		uint16_t audioPort;

		precliInfoGetAvPorts(info, &videoPort, &audioPort);
		const char *host = precliInfoGetHost(info);
		int port = precliInfoGetPort(info);
		const char *sessionId = precliInfoGetSessionId(info);
		size = sce_paf_snprintf(ctrl->buf, sizeof(ctrl->buf) - 1,
					"GET /sce/premo/session/ctrl HTTP/1.1\r\n"
					"Host: %s:%d\r\n"
					"SessionID: %s\r\n"
					"%s%s"
					"User-Agent: PREMO/1.0.0 libhttp/1.0.0\r\n"
					"Connection: close\r\n"
					"Pragma: no-cache\r\n"
					"Accept: */*; q=0.01\r\n"
					"Mode: av-start\r\n"
					"PREMO-Video-Port: %d\r\n"
					"PREMO-Audio-Port: %d\r\n"
					"\r\n",
					host, port, sessionId, withAuth ? "PREMO-Auth: " : "",
					withAuth ? ctrl->auth.header : "", videoPort, audioPort);
	} else {
		const char *host = precliInfoGetHost(info);
		int port = precliInfoGetPort(info);
		const char *sessionId = precliInfoGetSessionId(info);
		size = sce_paf_snprintf(ctrl->buf, sizeof(ctrl->buf) - 1,
					"GET /sce/premo/session/ctrl HTTP/1.1\r\n"
					"Host: %s:%d\r\n"
					"SessionID: %s\r\n"
					"%s%s"
					"User-Agent: PREMO/1.0.0 libhttp/1.0.0\r\n"
					"Connection: close\r\n"
					"Pragma: no-cache\r\n"
					"Accept: */*; q=0.01\r\n"
					"Mode: change-bitrate\r\n"
					"Bitrate: %d\r\n"
					"Max-Bitrate: %d\r\n"
					"Audio-Nagle: off\r\n"
					"\r\n",
					host, port, sessionId, withAuth ? "PREMO-Auth: " : "",
					withAuth ? ctrl->auth.header : "", request->bitrate,
					request->maxBitrate);
	}
	ctrl->buf[size] = '\0';
	return SaSocketSend(&ctrl->sock, ctrl->buf, size, NULL);
}

static int Request(PrecliCtrl *ctrl, const PrecliCtrlRequest *request, char withAuth)
{
	int ret = SaSocketOpen(&ctrl->sock, SA_SOCKET_STREAM);
	if (ret == 0) {
		precliReaderInit(&ctrl->reader, &ctrl->sock);
		ret = SaSocketSetSendTimeout(&ctrl->sock, 15);
		if (ret >= 0)
			ret = SaSocketSetRecvTimeout(&ctrl->sock, 15);
		if (ret >= 0)
			ret = SaSocketSetNoDelay(&ctrl->sock, 1);
		if (ret >= 0) {
			ret = SaSocketConnect(&ctrl->sock, precliInfoGetAddr(&ctrl->config->info),
					      sizeof(SceNetSockaddrIn));
			if (ret == 0) {
				ret = SendRequest(ctrl, request, withAuth);
				if (ret == 0)
					ret = ReceiveHeader(&ctrl->reader, ctrl->buf);
			}
		}
	}
	SaSocketClose(&ctrl->sock);
	return ret;
}

int precliCtrlRun(PrecliCtrl *ctrl)
{
	PrecliCtrlRequest request;
	uint32_t iv[4];
	uint32_t next = 0;
	int withAuth = 0;
	int ret = 0;

	if (ctrl->config->auth.encrypted &&
	    (ctrl->config->info.connectType == PRECLI_CONNECT_INTERNET ||
	     ctrl->config->info.connectType == PRECLI_CONNECT_INTERNET_GUEST))
		withAuth = 1;

	sce_paf_memcpy(&ctrl->auth, &ctrl->config->auth, sizeof(ctrl->auth));
	sce_paf_memcpy(iv, ctrl->auth.key, sizeof(iv));

	while (SaQueuePop(&ctrl->queue, &request, 0) == 0) {
		uint32_t current = iv[0];

		if (request.type == PRECLI_CTRL_FINISH)
			break;
		if (request.type != PRECLI_CTRL_CHANGE_BITRATE &&
		    request.type != PRECLI_CTRL_AV_START) {
			ret = PREMO_ERROR_NOT_SUPPORTED;
			break;
		}

		/* each kind of request has a header of its own: "chan", "av-s" */
		if (withAuth) {
			next = __builtin_rev((__builtin_rev(iv[0]) + 17) ^
					   (request.type == PRECLI_CTRL_CHANGE_BITRATE
						    ? 0x6368616E : 0x61762D73));
			iv[0] = next;
			precliAuthMakeHeaderWithIv(&ctrl->auth, &ctrl->config->client, iv);
			iv[0] = current;
		}
		ret = Request(ctrl, &request, withAuth);
		if (withAuth && ret == 0)
			iv[0] = next;
	}
	return ret;
}

void precliCtrlSetBitrate(PrecliCtrl *ctrl, int bitrate, int maxBitrate)
{
	PrecliCtrlRequest request;

	request.type = PRECLI_CTRL_CHANGE_BITRATE;
	request.bitrate = bitrate;
	request.maxBitrate = maxBitrate;
	SaQueuePush(&ctrl->queue, &request, 0);
}

void precliCtrlStartAv(PrecliCtrl *ctrl)
{
	PrecliCtrlRequest request;

	request.type = PRECLI_CTRL_AV_START;
	SaQueuePush(&ctrl->queue, &request, 0);
}
