/* The PREMO client: looks for the PS3, connects and runs the session's threads. */
#include <std/stdio.h>
#include <std/string.h>
#include "precli.h"

#define PRECLI_HEAP_SIZE	0x100000
#define PRECLI_CONNECT_MAX	6

/* PrecliRunSession's threads and connection, which it ends in reverse */
#define PRECLI_RUN_SESSION	0x01
#define PRECLI_RUN_VIDEO	0x02
#define PRECLI_RUN_AUDIO	0x04
#define PRECLI_RUN_PAD		0x08
#define PRECLI_RUN_CTRL		0x10

/* the ports a PS3 streams to over the network the user chose */
#define PRECLI_VIDEO_PORT	15000
#define PRECLI_AUDIO_PORT	15001

static void VideoThread(void *arg);
static void AudioThread(void *arg);
static void PadThread(void *arg);
static void CtrlThread(void *arg);

/* a PS3 whose address the registration has can be woken */
int precliRecordHasMac(const PrecliRecord *record)
{
	return record->ps3Mac[0] != 0 || record->ps3Mac[1] != 0 || record->ps3Mac[2] != 0 ||
	       record->ps3Mac[3] != 0 || record->ps3Mac[4] != 0 || record->ps3Mac[5] != 0;
}

void precliClientInit(PrecliClient *client, char mode)
{
	const char *type;

	sce_paf_memset(client, 0, sizeof(*client));
	SaNetGetMacAddr(client->mac);
	SaNetGetClientId(client->id);
	client->mode = mode;
	client->hdEnabled = 0;
	client->audioDelay = 1;
	if (mode == PRECLI_CLIENT_PHONE)
		type = "Phone";
	else if (mode == PRECLI_CLIENT_PC)
		type = "PC";
	else
		type = "VITA";
	client->type = type;
}

void precliAbort(Precli *precli)
{
	precli->aborted = 1;
	SaNetAbort();
	precliSearchAbort(&precli->search);
	precliSessionAbort(&precli->work.session);
	precliVideoAbort(&precli->work.video);
}

void precliTerm(Precli *precli)
{
	if (precli->state != PRECLI_STATE_IDLE) {
		precliAbort(precli);
		while (precli->state != PRECLI_STATE_IDLE)
			SaThreadSleep(16);
	}
	precliAvTerm();
	SaMemTerm();
}

int precliInit(Precli *precli, const PrecliRecord *record, char mode, PrecliCallback callback,
	       void *callbackArg)
{
	sce_paf_memset(precli, 0, sizeof(*precli));

	int ret = SaMemInit(PRECLI_HEAP_SIZE);
	if (ret >= 0) {
		ret = precliAvInit();
		if (ret < 0) {
			precliTerm(precli);
		} else {
			precli->callback = callback;
			precli->callbackArg = callbackArg;
			precli->work.config.callback = callback;
			precli->work.config.callbackArg = callbackArg;
			sce_paf_memcpy(&precli->work.config.record, record, sizeof(*record));
			precliClientInit(&precli->work.config.client, mode);
			precliInfoInit(&precli->work.config.info);
		}
	}
	return ret;
}

static int RunSession(Precli *precli, char type, unsigned int addr, uint16_t port,
		      uint16_t wakePort, int event, uint8_t *result)
{
	PrecliWork *work = &precli->work;
	PrecliConfig *config = &work->config;
	uint8_t done = 0;
	int ret;
	int message;
	SaThread videoThread;
	SaThread audioThread;
	SaThread padThread;
	SaThread ctrlThread;
	SceNetSockaddrIn sockAddr;
	char host[16];

	*result = PRECLI_EVENT_NONE;
	if (port == 0)
		return PREMO_ERROR_INVALID;

	sce_paf_memset(&videoThread, 0, sizeof(videoThread));
	sce_paf_memset(&audioThread, 0, sizeof(audioThread));
	sce_paf_memset(&padThread, 0, sizeof(padThread));
	sce_paf_memset(&ctrlThread, 0, sizeof(ctrlThread));

	ret = SaQueueInit(&work->queue, "SceRemotePlayPrecliQue", sizeof(int), 16);
	if (ret != 0)
		return ret;

	sockAddr.sin_family = SCE_NET_AF_INET;
	sockAddr.sin_port = sceNetHtons(port);
	sockAddr.sin_addr.s_addr = __builtin_rev(addr);
	sce_paf_snprintf(host, sizeof(host), "%3u.%3u.%3u.%3u", addr >> 24, (addr >> 16) & 0xFF,
			 (addr >> 8) & 0xFF, addr & 0xFF);
	precliInfoSetHost(&config->info, host);
	precliInfoSetPort(&config->info, port);
	precliInfoSetAddr(&config->info, &sockAddr);
	config->info.connectType = type;
	if (type == PRECLI_CONNECT_INTERNET_GUEST)
		precliInfoSetAvPorts(&config->info, PRECLI_VIDEO_PORT, PRECLI_AUDIO_PORT);

	do {
		ret = precliSessionInit(&work->session, config, wakePort);
		if (ret != 0)
			break;
		done = PRECLI_RUN_SESSION;
		ret = precliSessionConnect(&work->session);
		if (ret != 0)
			break;

		precliAuthInit(&config->auth, &config->record);
		precliAuthMakeHeader(&config->auth, &config->client);

		ret = SaWindowOpen(config->info.width, config->info.height);
		if (ret != 0)
			return ret;

		ret = precliVideoInit(&work->video, config);
		if (ret != 0)
			break;
		done |= PRECLI_RUN_VIDEO;
		if (SaThreadStart(&videoThread, "SceRemotePlayPrecliV", 93, VideoThread, work) != 0)
			break;

		SaAudioAcquire();
		ret = precliAudioInit(&work->audio, config);
		if (ret != 0)
			break;
		done |= PRECLI_RUN_AUDIO;
		if (SaThreadStart(&audioThread, "SceRemotePlayPrecliA", 75, AudioThread, work) != 0)
			break;

		ret = precliPadInit(&work->pad, config);
		if (ret != 0)
			break;
		done |= PRECLI_RUN_PAD;
		if (SaThreadStart(&padThread, "SceRemotePlayPrecliPad", 94, PadThread, work) != 0)
			break;

		ret = precliCtrlInit(&work->ctrl, config);
		if (ret != 0)
			break;
		done |= PRECLI_RUN_CTRL;
		if (SaThreadStart(&ctrlThread, "SceRemotePlayPrecliCtrl", 95, CtrlThread, work) != 0)
			break;

		if (type == PRECLI_CONNECT_INTERNET_GUEST)
			precliCtrlStartAv(&work->ctrl);

		precli->state = PRECLI_STATE_CONNECTED;
		precli->callback(event, config->info.execMode, precli->callbackArg);

		while (SaQueuePop(&work->queue, &message, 0) == 0) {
			if (message == PRECLI_EVENT_FINISHED || message == PRECLI_EVENT_RECONNECT ||
			    message == PRECLI_EVENT_NONE) {
				*result = message;
				precli->state = PRECLI_STATE_RUNNING;
				break;
			}
		}
	} while (0);

	if (done & PRECLI_RUN_CTRL) {
		precliCtrlAbort(&work->ctrl);
		SaThreadJoin(&ctrlThread);
		precliCtrlTerm(&work->ctrl);
	}
	if (done & PRECLI_RUN_PAD) {
		precliPadAbort(&work->pad);
		SaThreadJoin(&padThread);
		precliPadTerm(&work->pad);
	}
	if (done & PRECLI_RUN_AUDIO) {
		precliAudioAbort(&work->audio);
		SaThreadJoin(&audioThread);
		precliAudioTerm(&work->audio);
	}
	if (done & PRECLI_RUN_VIDEO) {
		precliVideoAbort(&work->video);
		SaThreadJoin(&videoThread);
		precliVideoTerm(&work->video);
	}
	if (done & PRECLI_RUN_SESSION)
		precliSessionTerm(&work->session);

	while (SaQueueGetCount(&work->queue) > 0 && SaQueuePop(&work->queue, &message, 0) == 0) {
		if (message == PRECLI_EVENT_FINISHED) {
			*result = PRECLI_EVENT_FINISHED;
			break;
		}
		if (message == PRECLI_EVENT_RECONNECT)
			*result = PRECLI_EVENT_RECONNECT;
	}
	SaQueueTerm(&work->queue);
	return ret;
}

/* tries the ways to reach the PS3 in turn; the way that worked goes to CONNECTED */
static int Connect(Precli *precli, const char *types, int num, unsigned int *addr, uint16_t *port,
		   char *connected, uint8_t *result)
{
	const PrecliRecord *record = &precli->work.config.record;
	char list[PRECLI_CONNECT_MAX];
	unsigned int mappedAddr = 0;
	unsigned int remoteLocalAddr = 0;
	unsigned int localAddr = 0;
	unsigned int localMask = 0;
	int ret = 0;
	int accessPoint = 0;
	int i;

	*connected = 0;
	if (num > PRECLI_CONNECT_MAX)
		num = PRECLI_CONNECT_MAX;
	for (i = 0; i < num; i++)
		list[i] = types[i];

	for (i = 0; i < num && !precli->aborted; i++) {
		char type = list[i];
		uint16_t wakePort = PREMO_PORT;

		*addr = 0;
		if (type <= 0 || type > PRECLI_CONNECT_INTERNET_GUEST) {
			ret = PREMO_ERROR_NOT_FOUND;
			continue;
		}

		precli->callback(PRECLI_EVENT_CONNECTING, type, precli->callbackArg);
		switch (type) {
		case PRECLI_CONNECT_DIRECT:
			if (record->apSsid[0] == 0) {
				ret = PREMO_ERROR_NOT_FOUND;
				break;
			}
			SaNetDisconnect();
			if (record != NULL)
				ret = SaNetConnect(1, (const char *)record->apSsid,
						   (const char *)record->apKey, record->ps3Mac);
			else
				ret = SaNetConnect(0, NULL, NULL, NULL);
			accessPoint = 1;
			if (ret == 0) {
				*port = PREMO_PORT;
				ret = precliSearch(&precli->search, record, NULL, addr);
				if (*addr == 0)
					ret = PREMO_ERROR_NOT_FOUND;
			} else if (ret == PREMO_ERROR_NET_CONNECTION) {
				ret = PREMO_ERROR_NOT_FOUND;
			}
			break;
		case PRECLI_CONNECT_ACCESS_POINT: {
			int lastError = ret;

			ret = SaNetConnect(0, NULL, NULL, NULL);
			if (ret == 0) {
				*port = PREMO_PORT;
				ret = precliSearch(&precli->search, record, record->ps3Mac, addr);
				if (*addr == 0)
					ret = PREMO_ERROR_NOT_FOUND;
			} else if (ret == PREMO_ERROR_NET_CONNECTION &&
				   lastError == PREMO_ERROR_NOT_FOUND) {
				ret = lastError;
			}
			break;
		}
		case PRECLI_CONNECT_INTERNET:
		case PRECLI_CONNECT_INTERNET_GUEST:
			ret = SaNetConnect(0, NULL, NULL, NULL);
			if (ret == 0) {
				SaRemoteAddr remote;

				mappedAddr = 0;
				ret = SaNpGetRemoteAddr(&remote);
				if (ret >= 0) {
					int interfaces;

					*addr = __builtin_rev(remote.addr);
					*port = sceNetNtohs(remote.port);
					remoteLocalAddr = __builtin_rev(remote.localAddr);
					wakePort = sceNetNtohs(remote.localPort);
					SaNetGetMappedAddr(&mappedAddr);
					mappedAddr = __builtin_rev(mappedAddr);
					interfaces = 1;
					SaNetGetInterfaces(&interfaces, &localAddr, &localMask);
					localAddr = __builtin_rev(localAddr);
					localMask = __builtin_rev(localMask);
				}
			}
			/* the PS3 is behind the same router: look for it there next */
			if (*addr != 0 && *addr == mappedAddr) {
				int sameNetwork = ((remoteLocalAddr ^ localAddr) & localMask) == 0;
				int insert = sameNetwork ? 2 : 1;

				if (num + insert <= PRECLI_CONNECT_MAX) {
					char *next = &list[i + 1];
					int j;

					for (j = num - 1; j > i; j--)
						list[j + insert] = list[j];
					if (sameNetwork)
						*next++ = PRECLI_CONNECT_ACCESS_POINT;
					*next = PRECLI_CONNECT_DIRECT;
					*addr = 0;
					num += insert;
				}
			}
			break;
		}

		if (precli->aborted)
			break;

		if (*addr != 0) {
			ret = RunSession(precli, type, *addr, *port, wakePort,
					 PRECLI_EVENT_CONNECTED, result);
			*connected = type;
			if (ret == PREMO_ERROR_NET_TIMEOUT || ret == PREMO_ERROR_NET_REFUSED) {
				if (type == PRECLI_CONNECT_INTERNET ||
				    type == PRECLI_CONNECT_INTERNET_GUEST)
					ret = PREMO_ERROR_NOT_FOUND_INTERNET;
				else
					ret = PREMO_ERROR_NOT_FOUND;
			}
		} else if (ret == 0) {
			if (type == PRECLI_CONNECT_INTERNET ||
			    type == PRECLI_CONNECT_INTERNET_GUEST)
				ret = PREMO_ERROR_NOT_FOUND_INTERNET;
		}

		if (accessPoint && *result != PRECLI_EVENT_RECONNECT) {
			SaNetDisconnect();
			accessPoint = 0;
		}
		if (precli->aborted)
			break;
		if (ret != PREMO_ERROR_NOT_FOUND && ret != PREMO_ERROR_NOT_FOUND_INTERNET)
			break;
	}

	if (precli->aborted)
		ret = PREMO_ERROR_ABORTED;
	return ret;
}

int precliRun(Precli *precli, const char *types, int num)
{
	uint8_t result = PRECLI_EVENT_NONE;
	char type = 0;
	unsigned int addr = 0;
	uint16_t port = 0;
	int ret;

	precli->state = PRECLI_STATE_RUNNING;

	ret = Connect(precli, types, num, &addr, &port, &type, &result);
	while (result == PRECLI_EVENT_RECONNECT) {
		int i;

		precli->callback(PRECLI_EVENT_RECONNECT, 0, precli->callbackArg);
		SaWindowClose();
		SaMemTerm();
		ret = SaMemInit(PRECLI_HEAP_SIZE);
		if (ret < 0) {
			result = PRECLI_EVENT_NONE;
			break;
		}

		unsigned int reconnectAddr = addr;
		result = PRECLI_EVENT_NONE;
		for (i = 0; i < 6; i++) {
			SaThreadSleep(500);
			if (precli->aborted)
				break;
		}
		if (precli->aborted) {
			ret = PREMO_ERROR_ABORTED;
		} else {
			if (type == PRECLI_CONNECT_DIRECT || type == PRECLI_CONNECT_ACCESS_POINT)
				precliSearch(&precli->search, &precli->work.config.record, NULL,
					     &reconnectAddr);
			if (reconnectAddr != 0)
				RunSession(precli, type, reconnectAddr, port, 0, PRECLI_EVENT_RETRY,
					   &result);
			if (type == PRECLI_CONNECT_DIRECT && result != PRECLI_EVENT_RECONNECT)
				SaNetDisconnect();
			ret = 0;
		}
	}

	SaAudioRelease();
	precli->callback(result, ret, precli->callbackArg);
	precli->state = PRECLI_STATE_IDLE;
	SaWindowClose();
	return ret;
}

int precliSetBitrate(Precli *precli, int level)
{
	precli->work.config.info.bitrateLevel = level;
	if (precli->state == PRECLI_STATE_CONNECTED) {
		int bitrate = precliInfoGetBitrate(&precli->work.config.info);

		precliCtrlSetBitrate(&precli->work.ctrl, bitrate, bitrate);
	}
	return 0;
}

int precliSendPad(Precli *precli, const PrecliPadData *data)
{
	int ret = 0;

	if (precli->state == PRECLI_STATE_CONNECTED)
		ret = precliPadSend(&precli->work.pad, data);
	return ret;
}

int precliSetAudioDelay(Precli *precli, char delay)
{
	if (delay <= 0)
		delay = 1;
	else if (delay > 4)
		delay = 4;
	precli->work.config.client.audioDelay = delay;
	if (precli->state == PRECLI_STATE_CONNECTED)
		precliAudioSetDelay(&precli->work.audio, delay);
	return 0;
}

void precliSetHdEnabled(Precli *precli, char enabled)
{
	precli->work.config.client.hdEnabled = enabled;
}

void precliGetInfo(Precli *precli, unsigned int *width, unsigned int *height, const char **nickname,
		   uint8_t *touchEnabled)
{
	*width = precli->work.config.info.width;
	*height = precli->work.config.info.height;
	if (nickname != NULL)
		*nickname = precli->work.config.info.nickname;
	if (touchEnabled != NULL)
		*touchEnabled = precli->work.config.info.touchEnabled;
}

static void VideoThread(void *arg)
{
	PrecliWork *work = arg;
	int event = PRECLI_EVENT_NONE;

	precliVideoRun(&work->video, &event);
	SaQueuePush(&work->queue, &event, 0);
	SaThreadExit();
}

static void AudioThread(void *arg)
{
	PrecliWork *work = arg;
	int event = PRECLI_EVENT_NONE;

	precliAudioRun(&work->audio, &event);
	SaQueuePush(&work->queue, &event, 0);
	SaThreadExit();
}

static void PadThread(void *arg)
{
	PrecliWork *work = arg;
	int event = PRECLI_EVENT_NONE;

	precliPadRun(&work->pad);
	SaQueuePush(&work->queue, &event, 0);
	SaThreadExit();
}

static void CtrlThread(void *arg)
{
	PrecliWork *work = arg;

	precliCtrlRun(&work->ctrl);
	SaThreadExit();
}
