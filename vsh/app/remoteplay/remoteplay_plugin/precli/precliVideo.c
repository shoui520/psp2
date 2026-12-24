/* The PREMO client's video connection. */
#include <std/stdio.h>
#include <std/string.h>
#include "precli.h"
#include "precliHttp.h"

#define VIDEO_RING_SIZE		0x90000
#define VIDEO_RING_ALIGN	256
#define VIDEO_PACKET_MAX	0x4B100
#define VIDEO_RECV_BUFFER_SIZE	0x40000
#define VIDEO_DATAGRAM_MAX	1500
#define VIDEO_WAIT_MAX		16000
/* a surface may take this many waits to come free */
#define VIDEO_LOCK_RETRY_MAX	800
#define VIDEO_LOCK_WAIT_MSEC	8
/* video this far behind audio skips to a frame it can decode alone */
#define VIDEO_LATE_MIN		3840
#define VIDEO_SKIP_MAX		13440

#define NO_TIMESTAMP		0xFFFFFFFFu

/* counts the frames each second shows */
static int s_frameCount;
static int s_frameSecond;

static inline int IsM4v(char codec)
{
	return codec == PRECLI_VIDEO_M4V || codec == PRECLI_VIDEO_M4HD;
}

int precliVideoTerm(PrecliVideo *video)
{
	char codec = precliInfoGetVideoCodec(&video->config->info);

	if (IsM4v(codec)) {
		precliM4vTerm(&video->decoder);
		precliM4vStop();
	} else {
		precliAvcTerm(&video->decoder);
		precliAvcStop();
	}
	SaSocketClose(&video->sock);
	video->aborted = 0;
	return 0;
}

static inline int InitVideo(PrecliVideo *video, const PrecliConfig *config)
{
	const PrecliInfo *info = &config->info;
	char codec = precliInfoGetVideoCodec(info);
	unsigned int width = config->info.width;
	unsigned int height = config->info.height;
	uint16_t videoPort;
	uint16_t audioPort;
	int ret;

	sce_paf_memset(video, 0, sizeof(*video));
	video->config = config;
	video->stream.config = config;
	video->stream.packetMax = VIDEO_PACKET_MAX;
	video->stream.encryptedFlag = PRECLI_FLAG_VIDEO_ENCRYPTED;
	video->stream.timestamp = 1;

	int surfaces = SaWindowIsReady();
	ret = SaRingInitAligned(&video->stream.ring, VIDEO_RING_SIZE, PRECLI_PACKET_HEADER_SIZE,
				VIDEO_RING_ALIGN);
	if (ret != 0)
		return ret;

	if (IsM4v(codec)) {
		ret = precliM4vStart();
		if (ret != 0)
			return ret;
		ret = precliM4vInit(&video->decoder, width, height, surfaces);
		if (ret != 0)
			return ret;
	} else if (codec == PRECLI_VIDEO_AVC_CAVLC || codec == PRECLI_VIDEO_AVC) {
		ret = precliAvcStart();
		if (ret != 0)
			return ret;
		ret = precliAvcInit(&video->decoder, codec, width, height, surfaces);
		if (ret != 0)
			return ret;
	} else {
		return PREMO_ERROR_NOT_SUPPORTED;
	}

	precliInfoGetAvPorts(info, &videoPort, &audioPort);
	ret = SaSocketOpen(&video->sock,
			   videoPort != 0 ? SA_SOCKET_DATAGRAM : SA_SOCKET_STREAM);
	if (ret != 0)
		return ret;
	if (videoPort == 0)
		precliReaderInit(&video->stream.reader, &video->sock);
	ret = SaSocketSetSendTimeout(&video->sock, 15);
	if (ret >= 0) {
		ret = SaSocketSetRecvTimeout(&video->sock, 15);
		if (ret >= 0) {
			ret = SaSocketSetRecvBufferSize(&video->sock, VIDEO_RECV_BUFFER_SIZE);
			if (ret >= 0)
				SaWindowSetMute(0);
		}
	}
	return ret;
}

static inline int RequestStream(PrecliVideo *video)
{
	const PrecliConfig *config = video->config;
	const PrecliInfo *info = &config->info;

	if (SaSocketConnect(&video->sock, precliInfoGetAddr(info), sizeof(SceNetSockaddrIn)) != 0)
		return PREMO_ERROR_STREAM_CONNECT;

	const char *host = precliInfoGetHost(info);
	int port = precliInfoGetPort(info);
	const char *sessionId = precliInfoGetSessionId(info);
	int bitrate = precliInfoGetBitrate(info);
	int size = sce_paf_snprintf(video->stream.buf, sizeof(video->stream.buf),
				    "GET /sce/premo/session/video HTTP/1.1\r\n"
				    "Host: %s:%d\r\n"
				    "SessionID: %s\r\n"
				    "PREMO-Video-Bitrate: %d\r\n"
				    "%s%s"
				    "User-Agent: PREMO/1.0.0 libhttp/1.0.0\r\n"
				    "Connection: keep-alive\r\n"
				    "Pragma: no-cache\r\n"
				    "Accept: */*; q=0.01\r\n"
				    "\r\n",
				    host, port, sessionId, bitrate,
				    config->auth.encrypted ? "PREMO-Auth: " : "",
				    config->auth.encrypted ? config->auth.header : "");
	return SaSocketSend(&video->sock, video->stream.buf, size, NULL);
}

static inline int ConnectStream(PrecliVideo *video)
{
	uint16_t videoPort;
	uint16_t audioPort;

	precliInfoGetAvPorts(&video->config->info, &videoPort, &audioPort);
	if (videoPort != 0 && audioPort != 0) {
		SceNetSockaddrIn addr;
		uint16_t bindVideoPort;
		uint16_t bindAudioPort;

		sce_paf_memset(&addr, 0, sizeof(addr));
		precliInfoGetAvPorts(&video->config->info, &bindVideoPort, &bindAudioPort);
		addr.sin_family = SCE_NET_AF_INET;
		addr.sin_port = sceNetHtons(bindVideoPort);
		return SaSocketBind(&video->sock, &addr, sizeof(addr));
	}
	return RequestStream(video);
}

int precliVideoInit(PrecliVideo *video, const PrecliConfig *config)
{
	int ret = InitVideo(video, config);
	if (ret == 0) {
		ret = ConnectStream(video);
		if (ret != 0)
			precliVideoTerm(video);
	}
	return ret;
}

static inline void CountFrame(SaRing *ring)
{
	int sec;
	int usec;

	s_frameCount++;
	precliClockGetTime(&sec, &usec);
	if (s_frameSecond != sec) {
		SaRingGetCount(ring);
		s_frameCount = 0;
		s_frameSecond = sec;
	}
}

static int RunStream(PrecliVideo *video, int *event)
{
	SaRing *ring = &video->stream.ring;
	void *surface = NULL;
	char codec = precliInfoGetVideoCodec(&video->config->info);
	char m4v = IsM4v(codec);
	uint8_t keyFrame = m4v ? 0 : 4;
	char cipher;
	int size;
	int surfaceSize;
	int idle = 0;
	int ret;

	precliCipherInit(&cipher);

	ret = ReceiveHeader(&video->stream.reader, video->stream.buf);
	if (ret == 0) {
		SaSocketSetNonBlock(&video->sock, 1);
		for (;;) {
			ret = precliStreamReceive(&video->stream, &cipher, keyFrame);
			if (ret < 0)
				break;

			if (SaRingGetCount(ring) == 0) {
				SaThreadSleep(1);
				if (++idle > VIDEO_WAIT_MAX) {
					ret = PREMO_ERROR_NOT_SUPPORTED;
					break;
				}
				continue;
			}

			PrecliPacket *packet = SaRingPeek(ring, &size);
			uint32_t timestamp = packet->timestamp;
			int count = SaRingGetCount(ring);
			uint32_t audioClock = precliClockGet(1);
			if (audioClock > timestamp && audioClock - timestamp >= VIDEO_LATE_MIN &&
			    video->stream.keyTimestamp != NO_TIMESTAMP &&
			    video->stream.keyTimestamp < audioClock + VIDEO_SKIP_MAX) {
				int i;

				for (i = 0; i < count - 1; i++) {
					if ((packet->flags[PRECLI_FLAG_FRAME] &
					     PRECLI_FRAME_TYPE_MASK) == keyFrame)
						break;
					SaRingPop(ring);
					packet = SaRingPeek(ring, &size);
					video->stream.flush = 1;
				}
				timestamp = packet->timestamp;
			}
			if (timestamp >= video->stream.keyTimestamp)
				video->stream.keyTimestamp = NO_TIMESTAMP;
			precliClockSet(0, timestamp);

			uint8_t hidden =
				(packet->flags[PRECLI_FLAG_FRAME] & PRECLI_FRAME_HIDDEN) != 0;
			int dataSize = size - PRECLI_PACKET_HEADER_SIZE;
			if (video->hidden != hidden) {
				video->hidden = hidden;
				SaWindowSetMute(hidden);
			}
			if (video->execMode != packet->flags[PRECLI_FLAG_EXEC_MODE]) {
				video->execMode = packet->flags[PRECLI_FLAG_EXEC_MODE];
				video->config->callback(PRECLI_EVENT_EXEC_MODE, video->execMode,
							video->config->callbackArg);
			}

			int decoded = 0;
			do {
				int retry = VIDEO_LOCK_RETRY_MAX;
				int used;
				char finished;

				while (surface == NULL && !video->aborted && retry-- > 0) {
					SaThreadSleep(VIDEO_LOCK_WAIT_MSEC);
					ret = SaWindowLock(&surface, &surfaceSize);
					if (ret != 0)
						break;
				}
				if (ret != 0 || retry < 0) {
					ret = PREMO_ERROR_NOT_SUPPORTED;
					break;
				}
				if (video->aborted)
					break;

				if (m4v) {
					if (video->stream.flush) {
						precliM4vFlush(&video->decoder);
						video->stream.flush = 0;
					}
					ret = precliM4vDecode(&video->decoder, timestamp,
							      packet->data + decoded,
							      dataSize - decoded, &used, surface,
							      &finished);
				} else {
					if (video->stream.flush) {
						precliAvcFlush(&video->decoder);
						video->stream.flush = 0;
					}
					ret = precliAvcDecode(&video->decoder, timestamp,
							      packet->data + decoded,
							      dataSize - decoded, &used, surface,
							      &finished);
				}
				if (ret != 0)
					break;
				decoded += used;
				if (finished) {
					ret = SaWindowUnlock(surface);
					if (ret != 0)
						break;
					surface = NULL;
					CountFrame(ring);
				}
			} while ((unsigned int)decoded < (unsigned int)dataSize);

			SaRingPop(ring);
			if (ret != 0)
				break;
			idle = 0;
		}
	}

	if (m4v)
		precliM4vFlush(&video->decoder);
	else
		precliAvcFlush(&video->decoder);
	precliCipherTerm(&cipher);
	if (video->stream.packetType == PRECLI_PACKET_FINISH)
		*event = PRECLI_EVENT_FINISHED;
	else if (video->stream.packetType == PRECLI_PACKET_RECONNECT)
		*event = PRECLI_EVENT_RECONNECT;
	else
		*event = PRECLI_EVENT_NONE;
	return ret;
}

static inline int RunDatagrams(PrecliVideo *video, int *event)
{
	const PrecliConfig *config = video->config;
	uint8_t type = 0;
	char cipher;
	int ret;

	precliCipherInit(&cipher);
	for (;;) {
		int frameSize = 0;
		int used = 0;
		void *surface = NULL;
		int received;
		int surfaceSize;
		char finished;
		uint8_t buf[VIDEO_DATAGRAM_MAX];
		PrecliPacket *packet = (PrecliPacket *)buf;

		char complete = 0;

		precliInfoGetVideoCodec(&video->config->info);
		do {
			ret = SaSocketRecv(&video->sock, buf, sizeof(buf), &received);
			if (ret != 0)
				break;

			int size = received - PRECLI_PACKET_HEADER_SIZE;
			type = PRECLI_PACKET_TYPE(packet);
			if (packet->flags[PRECLI_FLAG_VIDEO_ENCRYPTED] & 1)
				precliCipherDecrypt(&cipher, packet->data, size & ~15,
						    config->auth.key, config->auth.iv);
			if (frameSize + size > (int)sizeof(video->stream.buf))
				break;
			sce_paf_memcpy(&video->stream.buf[frameSize], packet->data, size);
			frameSize += size;
			complete = PRECLI_PACKET_LAST(packet) != 0;
		} while (!complete);
		if (!complete)
			break;

		ret = SaWindowLock(&surface, &surfaceSize);
		if (ret != 0)
			break;
		ret = precliM4vDecode(&video->decoder, 0, video->stream.buf, frameSize, &used,
				      surface, &finished);
		if (ret != 0)
			break;
		ret = SaWindowUnlock(surface);
		if (ret != 0)
			break;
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

int precliVideoRun(PrecliVideo *video, int *event)
{
	uint16_t videoPort;
	uint16_t audioPort;
	int ret;

	precliInfoGetAvPorts(&video->config->info, &videoPort, &audioPort);
	SaWindowClear();
	if (videoPort != 0 && audioPort != 0)
		ret = RunDatagrams(video, event);
	else
		ret = RunStream(video, event);
	SaWindowSetMute(0);
	return ret;
}

void precliVideoAbort(PrecliVideo *video)
{
	if (video->config != NULL) {
		video->aborted = 1;
		SaSocketAbort(&video->sock);
	}
}
