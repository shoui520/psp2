/* The PREMO client's pad reports. */
#include <std/stdio.h>
#include <std/string.h>
#include "precli.h"
#include "precliHttp.h"

#define PAD_QUEUE_MAX		30
/* a request carries this many reports */
#define PAD_REPORT_MAX		30
#define PAD_REPORT_SIZE		128
#define PAD_WAIT_MSEC		30000
#define PAD_PUSH_MSEC		1000

#define PAD_TYPE_FINISH		254
#define PAD_STATUS_IDLE		2

int precliPadSend(PrecliPad *pad, const PrecliPadData *data)
{
	int ret = 0;

	if (SaQueueGetCount(&pad->queue) < PAD_QUEUE_MAX)
		ret = SaQueuePush(&pad->queue, data, PAD_PUSH_MSEC);
	return ret;
}

void precliPadTerm(PrecliPad *pad)
{
	SaPadSetListener(NULL, NULL);
	SaSocketClose(&pad->sock);
	SaQueueTerm(&pad->queue);
}

static void OnPad(const void *data, void *arg)
{
	PrecliPad *pad = arg;

	if (SaQueueGetCount(&pad->queue) < PAD_QUEUE_MAX)
		SaQueuePush(&pad->queue, data, PAD_PUSH_MSEC);
}

int precliPadInit(PrecliPad *pad, const PrecliConfig *config)
{
	int ret;

	sce_paf_memset(pad, 0, sizeof(*pad));
	pad->config = config;
	pad->index = 1;

	ret = SaQueueInit(&pad->queue, "SceRemotePlayPrecliPadQue", sizeof(PrecliPadData),
			  PAD_QUEUE_MAX);
	if (ret == 0) {
		ret = SaSocketOpen(&pad->sock, SA_SOCKET_STREAM);
		if (ret != 0) {
			precliPadTerm(pad);
			return ret;
		}
		precliReaderInit(&pad->reader, &pad->sock);
		ret = SaSocketSetSendTimeout(&pad->sock, 15);
		if (ret < 0)
			return ret;
		ret = SaSocketSetRecvTimeout(&pad->sock, 15);
		if (ret < 0)
			return ret;
		ret = SaSocketSetNoDelay(&pad->sock, 1);
		if (ret < 0)
			return ret;
		ret = SaSocketConnect(&pad->sock, precliInfoGetAddr(&pad->config->info),
				      sizeof(SceNetSockaddrIn));
		if (ret == 0)
			SaPadSetListener(OnPad, pad);
	}
	return ret;
}

static inline int SendReports(PrecliPad *pad, uint32_t *key, uint32_t *counter)
{
	const PrecliInfo *info = &pad->config->info;
	const PrecliAuth *auth = &pad->config->auth;
	int encrypt = 0;
	int keepAlive = 0;
	char encrypted[PAD_REPORT_SIZE + 8];
	char cipher;
	int count = 0;
	int ret;

	if (auth->encrypted && (info->connectType == PRECLI_CONNECT_INTERNET ||
				info->connectType == PRECLI_CONNECT_INTERNET_GUEST))
		encrypt = 1;
	if (info->connectType == PRECLI_CONNECT_INTERNET ||
	    info->connectType == PRECLI_CONNECT_INTERNET_GUEST)
		keepAlive = 1;
	precliCipherInit(&cipher);

	const char *host = precliInfoGetHost(info);
	int port = precliInfoGetPort(info);
	const char *sessionId = precliInfoGetSessionId(info);
	int size = sce_paf_snprintf(pad->buf, sizeof(pad->buf),
				    "POST /sce/premo/session/pad HTTP/1.1\r\n"
				    "Host: %s:%d\r\n"
				    "SessionID: %s\r\n"
				    "User-Agent: PREMO/1.0.0 libhttp/1.0.0\r\n"
				    "Connection: keep-alive\r\n"
				    "PREMO-Pad-Index: %d\r\n"
				    "Pragma: no-cache\r\n"
				    "Accept: */*; q=0.01\r\n"
				    "Content-Length: %d\r\n"
				    "\r\n",
				    host, port, sessionId, pad->index,
				    PAD_REPORT_SIZE * PAD_REPORT_MAX);
	ret = SaSocketSend(&pad->sock, pad->buf, size, NULL);
	if (ret == 0) {
		PrecliPadData *data = (PrecliPadData *)pad->buf;
		char *out = pad->buf;

		sce_paf_memset(pad->buf, 0, PAD_REPORT_SIZE + 6);
		if (encrypt)
			out = encrypted;

		do {
			ret = SaQueuePop(&pad->queue, data, PAD_WAIT_MSEC);
			if (ret != 0) {
				if (ret != PREMO_ERROR_TIMEOUT)
					break;
				if (!keepAlive)
					continue;
				sce_paf_memset(data, 0, sizeof(*data));
				data->status = PAD_STATUS_IDLE;
			}
			if (data->type == PAD_TYPE_FINISH) {
				ret = PREMO_ERROR_ABORTED;
				break;
			}
			if (encrypt) {
				*counter += 17;
				key[0] = __builtin_rev(*counter);
				precliCipherEncryptTo(&cipher, data, out, PAD_REPORT_SIZE, key,
						      auth->iv);
			}
			ret = SaSocketSend(&pad->sock, out, PAD_REPORT_SIZE, NULL);
			if (ret != 0)
				break;
			count++;
			pad->index++;
		} while (count < PAD_REPORT_MAX);
	}
	precliCipherTerm(&cipher);
	return ret;
}

int precliPadRun(PrecliPad *pad)
{
	uint32_t key[4];
	int ret;

	sce_paf_memcpy(key, pad->config->auth.key, sizeof(key));
	do {
		uint32_t counter = __builtin_rev(key[0]);

		ret = SendReports(pad, key, &counter);
		if (ret == 0)
			ret = ReceiveHeader(&pad->reader, pad->buf);
	} while (ret == 0);
	return ret;
}

void precliPadAbort(PrecliPad *pad)
{
	PrecliPadData data;

	data.type = PAD_TYPE_FINISH;
	SaQueuePush(&pad->queue, &data, PAD_PUSH_MSEC);
	SaSocketAbort(&pad->sock);
}
