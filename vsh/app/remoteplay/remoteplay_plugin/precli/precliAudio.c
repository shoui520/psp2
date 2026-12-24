/* The PREMO client's audio connection. */
#include <std/stdio.h>
#include <std/string.h>
#include "precli.h"
#include "precliHttp.h"

#define AUDIO_RING_SIZE		0x9000
#define AUDIO_PACKET_MAX	2048
#define AUDIO_ATRAC_FRAME_SIZE	192
#define AUDIO_WAIT_MAX		1150
/* how far audio may be behind video, in the packets' clock */
#define AUDIO_LATE_MAX		5760

void precliAudioTerm(PrecliAudio *audio)
{
	SaSocketClose(&audio->sock);
	SaAudioClose();
	if (precliInfoGetAudioCodec(&audio->config->info) == PRECLI_AUDIO_M4A) {
		precliM4aTerm(&audio->decoder);
		precliM4aStop();
	} else {
		precliAtracTerm(&audio->decoder);
		precliAtracStop();
	}
	SaRingTerm(&audio->stream.ring);
}

static inline void SetDelay(PrecliAudio *audio, int delay)
{
	const char drop[4] = { 10, 30, 60, 90 };
	const char keep[4] = { 5, 25, 55, 85 };
	const char start[4] = { 0, 10, 25, 45 };

	audio->dropCount = drop[delay - 1];
	audio->keepCount = keep[delay - 1];
	audio->startCount = start[delay - 1];
}

static inline int InitAudio(PrecliAudio *audio, const PrecliConfig *config)
{
	const PrecliInfo *info = &config->info;
	int bufferSize = 0;
	uint16_t videoPort;
	uint16_t audioPort;
	int ret;

	sce_paf_memset(audio, 0, sizeof(*audio));
	audio->config = config;
	audio->stream.config = config;
	audio->stream.encryptedFlag = PRECLI_FLAG_AUDIO_ENCRYPTED;
	audio->stream.packetMax = AUDIO_PACKET_MAX;
	audio->stream.timestamp = 1;
	SetDelay(audio, config->client.audioDelay);

	ret = SaRingInit(&audio->stream.ring, AUDIO_RING_SIZE);
	if (ret != 0)
		return ret;

	if (precliInfoGetAudioCodec(info) == PRECLI_AUDIO_M4A) {
		ret = precliM4aStart();
		if (ret != 0)
			return ret;
		ret = precliM4aInit(&audio->decoder);
		if (ret != 0)
			return ret;
	} else {
		ret = precliAtracStart();
		if (ret != 0)
			return ret;
		ret = precliAtracInit(&audio->decoder, AUDIO_ATRAC_FRAME_SIZE);
		if (ret != 0)
			return ret;
	}

	ret = SaAudioOpen(2, 16, 1024, 48000, &bufferSize);
	if (ret != 0)
		return ret;

	precliInfoGetAvPorts(info, &videoPort, &audioPort);
	ret = SaSocketOpen(&audio->sock,
			   videoPort != 0 ? SA_SOCKET_DATAGRAM : SA_SOCKET_STREAM);
	if (ret != 0)
		return ret;
	if (videoPort == 0)
		precliReaderInit(&audio->stream.reader, &audio->sock);
	ret = SaSocketSetSendTimeout(&audio->sock, 15);
	if (ret >= 0)
		ret = SaSocketSetRecvTimeout(&audio->sock, 15);
	return ret;
}

static inline int RequestStream(PrecliAudio *audio)
{
	const PrecliConfig *config = audio->config;
	const PrecliInfo *info = &config->info;

	if (SaSocketConnect(&audio->sock, precliInfoGetAddr(info), sizeof(SceNetSockaddrIn)) != 0)
		return PREMO_ERROR_STREAM_CONNECT;

	const char *host = precliInfoGetHost(info);
	int port = precliInfoGetPort(info);
	const char *sessionId = precliInfoGetSessionId(info);
	int size = sce_paf_snprintf(audio->stream.buf, sizeof(audio->stream.buf),
				    "GET /sce/premo/session/audio HTTP/1.1\r\n"
				    "Host: %s:%d\r\n"
				    "SessionID: %s\r\n"
				    "%s%s"
				    "User-Agent: PREMO/1.0.0 libhttp/1.0.0\r\n"
				    "Connection: keep-alive\r\n"
				    "Pragma: no-cache\r\n"
				    "Accept: */*; q=0.01\r\n"
				    "\r\n",
				    host, port, sessionId,
				    config->auth.encrypted ? "PREMO-Auth: " : "",
				    config->auth.encrypted ? config->auth.header : "");
	return SaSocketSend(&audio->sock, audio->stream.buf, size, NULL);
}

static inline int ConnectStream(PrecliAudio *audio)
{
	uint16_t videoPort;
	uint16_t audioPort;

	precliInfoGetAvPorts(&audio->config->info, &videoPort, &audioPort);
	if (videoPort != 0 && audioPort != 0) {
		SceNetSockaddrIn addr;
		uint16_t bindVideoPort;
		uint16_t bindAudioPort;

		sce_paf_memset(&addr, 0, sizeof(addr));
		precliInfoGetAvPorts(&audio->config->info, &bindVideoPort, &bindAudioPort);
		addr.sin_family = SCE_NET_AF_INET;
		addr.sin_port = sceNetHtons(bindAudioPort);
		return SaSocketBind(&audio->sock, &addr, sizeof(addr));
	}
	return RequestStream(audio);
}

int precliAudioInit(PrecliAudio *audio, const PrecliConfig *config)
{
	int ret = InitAudio(audio, config);
	if (ret == 0) {
		ret = ConnectStream(audio);
		if (ret != 0)
			precliAudioTerm(audio);
	}
	return ret;
}

static int RunStream(PrecliAudio *audio, int *event)
{
	SaRing *ring = &audio->stream.ring;
	int m4a = 0;
	char cipher;
	int size;
	int ret;

	if (precliInfoGetAudioCodec(&audio->config->info) == PRECLI_AUDIO_M4A)
		m4a = 1;
	precliCipherInit(&cipher);

	ret = ReceiveHeader(&audio->stream.reader, audio->stream.buf);
	if (ret == 0) {
		SaSocketSetNonBlock(&audio->sock, 1);
		audio->waitCount = 1;
		for (;;) {
			ret = precliStreamReceive(&audio->stream, &cipher, 255);
			if (ret < 0)
				break;

			if (audio->delay != 0) {
				SetDelay(audio, audio->delay);
				audio->delay = 0;
			}

			int count = SaRingGetCount(ring);
			if ((audio->waitCount == 0 && count != 0) ||
			    (audio->waitCount != 0 && count > audio->startCount)) {
				int queued = SaRingGetCount(ring);
				PrecliPacket *packet = SaRingPeek(ring, &size);
				unsigned int i;

				if (queued >= audio->dropCount) {
					for (i = 0; i < (unsigned int)(queued - audio->keepCount);
					     i++) {
						SaRingPop(ring);
						packet = SaRingPeek(ring, &size);
					}
					queued = SaRingGetCount(ring);
				}
				if (queued >= 7) {
					int videoClock = precliClockGet(0);

					for (i = 0; i < (unsigned int)(queued - 1); i++) {
						if (videoClock - (int)packet->timestamp <=
						    AUDIO_LATE_MAX)
							break;
						SaRingPop(ring);
						packet = SaRingPeek(ring, &size);
					}
				}
				precliClockSet(1, packet->timestamp);

				int dataSize = size - PRECLI_PACKET_HEADER_SIZE;
				void *out = SaAudioGetBuffer();
				if (out != NULL) {
					if (m4a)
						precliM4aDecode(&audio->decoder, packet->data,
								dataSize, out);
					else
						precliAtracDecode(&audio->decoder, packet->data,
								  dataSize, out);
					SaAudioOutput(out);
				}
				SaRingPop(ring);
				audio->waitCount = 0;
			} else {
				audio->waitCount++;
				if (audio->waitCount >= AUDIO_WAIT_MAX) {
					ret = PREMO_ERROR_NET_TIMEOUT;
					break;
				}
				SaAudioWait();
			}
		}
	}

	precliCipherTerm(&cipher);
	if (audio->stream.packetType == PRECLI_PACKET_FINISH)
		*event = PRECLI_EVENT_FINISHED;
	else if (audio->stream.packetType == PRECLI_PACKET_RECONNECT)
		*event = PRECLI_EVENT_RECONNECT;
	else
		*event = PRECLI_EVENT_NONE;
	return ret;
}

static inline int RunDatagrams(PrecliAudio *audio, int *event)
{
	const PrecliConfig *config = audio->config;
	PrecliPacket *packet = (PrecliPacket *)audio->stream.buf;
	int m4a = 0;
	uint8_t type = 0;
	char cipher;
	int received;
	int ret;

	if (precliInfoGetAudioCodec(&config->info) == PRECLI_AUDIO_M4A)
		m4a = 1;
	precliCipherInit(&cipher);

	for (;;) {
		ret = SaSocketRecv(&audio->sock, packet, sizeof(audio->stream.buf), &received);
		if (ret != 0 || received <= 0)
			break;

		type = PRECLI_PACKET_TYPE(packet);
		void *out = SaAudioGetBuffer();
		if (out != NULL) {
			int size = received - PRECLI_PACKET_HEADER_SIZE;

			if (packet->flags[PRECLI_FLAG_AUDIO_ENCRYPTED] & 1)
				precliCipherDecrypt(&cipher, packet->data, size & ~15,
						    config->auth.key, config->auth.iv);
			if (m4a)
				precliM4aDecode(&audio->decoder, packet->data, size, out);
			else
				precliAtracDecode(&audio->decoder, packet->data, size, out);
			SaAudioOutput(out);
		}
	}

	precliCipherTerm(&cipher);
	if (type == PRECLI_PACKET_FINISH)
		*event = PRECLI_EVENT_FINISHED;
	else if (type == PRECLI_PACKET_RECONNECT)
		*event = PRECLI_EVENT_RECONNECT;
	else
		*event = PRECLI_EVENT_NONE;
	return ret;
}

int precliAudioRun(PrecliAudio *audio, int *event)
{
	uint16_t videoPort;
	uint16_t audioPort;

	precliInfoGetAvPorts(&audio->config->info, &videoPort, &audioPort);
	if (videoPort != 0 && audioPort != 0)
		return RunDatagrams(audio, event);
	return RunStream(audio, event);
}

int precliAudioAbort(PrecliAudio *audio)
{
	return SaSocketAbort(&audio->sock);
}

void precliAudioSetDelay(PrecliAudio *audio, int delay)
{
	audio->delay = delay;
}
