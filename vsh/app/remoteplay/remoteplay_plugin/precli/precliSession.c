/* Opens a session: asks the PS3 for one and reads what it chose. */
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "precli.h"

#define SESSION_CONNECT_MAX	8
#define SESSION_WAIT_MAX	10
#define SESSION_WAIT_MSEC	500

#define PREMO_VERSION_MAJOR	0
#define PREMO_VERSION_MINOR	4

/* PREMO-Application-Reason */
#define PS3_ERROR_IN_USE		((int)0x80029840)
#define PS3_ERROR_NOT_REGISTERED	((int)0x80029842)
#define PS3_ERROR_NOT_REGISTERED_USER	((int)0x80029843)
#define PS3_ERROR_SIGNIN		((int)0x80029844)

typedef struct WakePacket {
	uint8_t sync[6];
	uint8_t mac[16][6];
} WakePacket;

int precliSessionInit(PrecliSession *session, PrecliConfig *config, uint16_t wakePort)
{
	sce_paf_memset(session, 0, sizeof(*session));
	session->config = config;
	session->wakePort = wakePort;
	return 0;
}

void precliSessionTerm(PrecliSession *session)
{
	session->aborted = 0;
}

static int ReceiveSession(PrecliSession *session)
{
	int major = 0;
	int minor = 0;
	int length;
	int ret;

	ret = precliReaderGetLine(&session->reader, session->buf, PRECLI_BUFFER_SIZE, &length);
	if (ret != 0)
		return ret;
	if (sce_paf_strncmp("HTTP/1.1 ", session->buf, 9) != 0)
		return PREMO_ERROR_HTTP_RESPONSE;

	int result = PREMO_ERROR_HTTP_STATUS;
	if (sce_paf_strncmp("200", session->buf + 9, 3) == 0)
		result = 0;

	for (;;) {
		ret = precliReaderGetLine(&session->reader, session->buf, PRECLI_BUFFER_SIZE,
					  &length);
		if (ret != 0)
			return ret;
		if (length == 0)
			break;

		if (sce_paf_strncmp("SessionID: ", session->buf, 11) == 0) {
			precliInfoSetSessionId(&session->config->info, session->buf + 11);
		} else if (sce_paf_strncmp("PREMO-Trans-Mode: ", session->buf, 18) == 0) {
			const char *value = session->buf + 18;

			if (sce_paf_strcmp(value, "peer") == 0)
				session->config->auth.encrypted = 1;
			else if (sce_paf_strcmp(value, "group") == 0)
				session->config->auth.encrypted = 2;
			else
				session->config->auth.encrypted = 0;
		} else if (sce_paf_strncmp("PREMO-Nonce: ", session->buf, 13) == 0) {
			const char *value = session->buf + 13;

			ret = precliBase64Decode(value, sce_paf_strlen(value),
						 session->config->auth.nonce,
						 sizeof(session->config->auth.nonce));
			if (ret < 0)
				return ret;
		} else if (sce_paf_strncmp("PREMO-Video-Codec: ", session->buf, 19) == 0) {
			const char *value = session->buf + 19;

			if (sce_paf_strcmp(value, "AVC/CAVLC") == 0)
				precliInfoSetVideoCodec(&session->config->info,
							PRECLI_VIDEO_AVC_CAVLC);
			else if (sce_paf_strcmp(value, "AVC") == 0)
				precliInfoSetVideoCodec(&session->config->info, PRECLI_VIDEO_AVC);
			else if (sce_paf_strcmp(value, "M4HD") == 0)
				precliInfoSetVideoCodec(&session->config->info, PRECLI_VIDEO_M4HD);
			else
				precliInfoSetVideoCodec(&session->config->info, PRECLI_VIDEO_M4V);
		} else if (sce_paf_strncmp("PREMO-Audio-Codec: ", session->buf, 19) == 0) {
			if (sce_paf_strcmp(session->buf + 19, "M4A") == 0)
				precliInfoSetAudioCodec(&session->config->info, PRECLI_AUDIO_M4A);
			else
				precliInfoSetAudioCodec(&session->config->info, PRECLI_AUDIO_ATRAC);
		} else if (sce_paf_strncmp("PREMO-Video-Resolution: ", session->buf, 24) == 0) {
			char *next;
			int width = sce_paf_strtol(session->buf + 24, &next, 10);

			if (*next++ == 'x') {
				int height = sce_paf_strtol(next, NULL, 10);

				session->config->info.width = width;
				session->config->info.height = height;
			}
		} else if (sce_paf_strncmp("PREMO-Exec-Mode: ", session->buf, 17) == 0) {
			const char *value = session->buf + 17;

			if (sce_paf_strcmp(value, "VSH") == 0)
				session->config->info.execMode = PRECLI_EXEC_VSH;
			else if (sce_paf_strcmp(value, "GAME") == 0)
				session->config->info.execMode = PRECLI_EXEC_GAME;
			else if (sce_paf_strcmp(value, "PS1") == 0)
				session->config->info.execMode = PRECLI_EXEC_PS1;
			else if (sce_paf_strcmp(value, "SUBDISPLAY") == 0)
				session->config->info.execMode = PRECLI_EXEC_SUBDISPLAY;
			else
				session->config->info.execMode = PRECLI_EXEC_VSH;
		} else if (sce_paf_strncmp("PREMO-PS3-Nickname: ", session->buf, 20) == 0) {
			const char *value = session->buf + 20;
			char nickname[128];

			ret = precliBase64Decode(value, sce_paf_strlen(value), nickname, 124);
			if (ret < 0)
				return ret;
			nickname[ret] = '\0';
			precliInfoSetNickname(&session->config->info, nickname);
		} else if (sce_paf_strncmp("PREMO-Touch: ", session->buf, 13) == 0) {
			session->config->info.touchEnabled =
				sce_paf_strcmp(session->buf + 13, "on") == 0;
		} else if (sce_paf_strncmp("PREMO-Application-Reason: ", session->buf, 26) == 0) {
			result = sce_paf_strtol(session->buf + 26, NULL, 16);
			switch (result) {
			case PS3_ERROR_IN_USE:
				result = PREMO_ERROR_PS3_IN_USE;
				break;
			case PS3_ERROR_NOT_REGISTERED:
			case PS3_ERROR_NOT_REGISTERED_USER:
				result = PREMO_ERROR_NOT_REGISTERED;
				break;
			case PS3_ERROR_SIGNIN:
				result = PREMO_ERROR_PS3_SIGNIN;
				break;
			}
		} else if (sce_paf_strncmp("PREMO-Version: ", session->buf, 15) == 0) {
			char *next;

			major = sce_paf_strtol(session->buf + 15, &next, 10);
			if (*next++ == '.')
				minor = sce_paf_strtol(next, NULL, 10);
		}
	}

	if (result == 0 && !precliInfoIsValid(&session->config->info))
		result = PREMO_ERROR_HTTP_RESPONSE;
	if (result != 0)
		return result;

	if (major != PREMO_VERSION_MAJOR)
		return major > PREMO_VERSION_MAJOR ? PREMO_ERROR_UPDATE_REQUIRED
						   : PREMO_ERROR_VERSION;
	if (minor > PREMO_VERSION_MINOR)
		return 0;
	return minor == 0 ? PREMO_ERROR_HTTP_CLOSED : 0;
}

static inline int SendSessionRequest(PrecliSession *session)
{
	const PrecliInfo *info = &session->config->info;
	int registered = precliRecordHasMac(&session->config->record);
	char connectType = info->connectType;
	char internet = 0;
	const char *audioBitrate = NULL;
	char clientId[28];
	char nickname[256];
	char userName[348];
	int ret;

	if (connectType == PRECLI_CONNECT_INTERNET || connectType == PRECLI_CONNECT_INTERNET_GUEST)
		internet = 1;

	ret = SaNetGetNickname(nickname, sizeof(nickname));
	if (ret != 0)
		return ret;
	precliBase64Encode(nickname, userName, sce_paf_strlen(nickname));

	if (registered) {
		ret = precliBase64Encode(session->config->client.id, clientId,
					 sizeof(session->config->client.id));
		clientId[ret] = '\0';
	} else {
		sce_paf_strncpy(clientId, "MTIzNDU2Nzg5MDEyMzQ1Ng==", 27);
	}

	char *buf = session->buf;
	if (connectType == PRECLI_CONNECT_INTERNET)
		audioBitrate = "72000\r\n";
	else if (connectType == PRECLI_CONNECT_INTERNET_GUEST)
		audioBitrate = "48000\r\n";

	const char *host = precliInfoGetHost(info);
	uint16_t port = precliInfoGetPort(info);
	const char *platform = session->config->client.type;
	const char *hdCodec = session->config->client.hdEnabled ? "M4HD," : "";
	int bitrate = precliInfoGetBitrate(info);
	int size = sce_paf_snprintf(buf, PRECLI_BUFFER_SIZE,
				    "GET /sce/premo/session HTTP/1.1\r\n"
				    "Host: %s:%d\r\n"
				    "User-Agent: PREMO/1.0.0 libhttp/1.0.0\r\n"
				    "PREMO-PSPId: %s\r\n"
				    "PREMO-Version: %d.%d\r\n"
				    "PREMO-Mode: PREMO\r\n"
				    "PREMO-Platform-Info: %s\r\n"
				    "PREMO-Pad-Info: PSP-Pad\r\n"
				    "PREMO-UserName: %s\r\n"
				    "PREMO-Video-Codec-Ability: %sAVC,M4V\r\n"
				    "PREMO-Video-Resolution-Ability: %dx%d\r\n"
				    "PREMO-Video-Bitrate: %d\r\n"
				    "PREMO-Audio-Codec-Ability: M4A\r\n"
				    "%s%s"
				    "PREMO-RTP-Size: 1300\r\n"
				    "PREMO-Trans: %s\r\n"
				    "PREMO-Touch-Ability: capable\r\n"
				    "PREMO-VideoOut-Ctrl: capable\r\n",
				    host, port, clientId, PREMO_VERSION_MAJOR, PREMO_VERSION_MINOR,
				    platform, userName, hdCodec, 960, 544, bitrate,
				    audioBitrate != NULL ? "PREMO-Audio-Bitrate: " : "",
				    audioBitrate != NULL ? audioBitrate : "",
				    registered ? "capable" : "disable");
	int rest = PRECLI_BUFFER_SIZE - size;

	if (internet) {
		char loginId[68];

		SaNpGetLoginId(loginId);
		size += sce_paf_snprintf(&session->buf[size], rest, "PREMO-SIGNIN-ID: ");
		size += precliBase64Encode(loginId, &session->buf[size], sce_paf_strlen(loginId));
		size += sce_paf_snprintf(&session->buf[size], PRECLI_BUFFER_SIZE - size, "\r\n");
		rest = PRECLI_BUFFER_SIZE - size;
	}
	size += sce_paf_snprintf(&session->buf[size], rest,
				 "Connection: keep-alive\r\n"
				 "Pragma: no-cache\r\n"
				 "Accept: */*; q=0.01\r\n"
				 "\r\n");
	return SaSocketSend(&session->sock, session->buf, size, NULL);
}

/* connects to the PS3, which may have to wake up first; *failed when it is no use to go on */
static inline int ConnectSocket(PrecliSession *session, const SceNetSockaddrIn *addr,
				SaSocket *wakeSock, const SceNetSockaddrIn *wakeAddr, char *failed)
{
	int ret = 0;
	int i;

	*failed = 0;
	for (i = 0; i < SESSION_CONNECT_MAX && !session->aborted; i++) {
		ret = SaSocketOpen(&session->sock, SA_SOCKET_STREAM);
		if (ret != 0) {
			*failed = 1;
			break;
		}
		if (wakeSock != NULL && session->wakePort != 0)
			SaSocketSendTo(wakeSock, session->buf, sizeof(WakePacket), NULL, wakeAddr,
				       sizeof(*wakeAddr));
		ret = SaSocketSetSendTimeout(&session->sock, 5);
		if (ret < 0) {
			*failed = 1;
			break;
		}
		ret = SaSocketConnect(&session->sock, addr, sizeof(*addr));
		if (ret == 0 ||
		    (ret != PREMO_ERROR_NET_TIMEOUT && ret != PREMO_ERROR_NET_REFUSED))
			break;
		SaSocketClose(&session->sock);
		if (ret != PREMO_ERROR_NET_TIMEOUT) {
			int wait;

			for (wait = 0; wait < SESSION_WAIT_MAX; wait++) {
				SaThreadSleep(SESSION_WAIT_MSEC);
				if (session->aborted)
					break;
			}
		}
	}
	return ret;
}

int precliSessionConnect(PrecliSession *session)
{
	const PrecliInfo *info = &session->config->info;
	const SceNetSockaddrIn *addr;
	SceNetSockaddrIn wakeAddr;
	SaSocket wakeSock;
	char wake = 0;
	char failed;
	int ret = 0;
	int i;

	if (info->connectType == PRECLI_CONNECT_INTERNET ||
	    info->connectType == PRECLI_CONNECT_INTERNET_GUEST)
		wake = 1;

	addr = precliInfoGetAddr(info);
	sce_paf_memcpy(&wakeAddr, addr, sizeof(wakeAddr));
	wakeAddr.sin_port = sceNetHtons(session->wakePort);

	do {
		session->buf = SaMemAlloc(PRECLI_BUFFER_SIZE);
		if (session->buf == NULL) {
			ret = PREMO_ERROR_NO_MEMORY;
			break;
		}

		if (wake) {
			ret = SaSocketOpen(&wakeSock, SA_SOCKET_ADHOC_WAKE);
			if (ret != 0)
				break;
			WakePacket *packet = (WakePacket *)session->buf;
			for (i = 0; i < 6; i++)
				packet->sync[i] = 0xFF;
			for (i = 0; i < 16; i++)
				sce_paf_memcpy(packet->mac[i], session->config->record.ps3Mac, 6);
		}

		ret = ConnectSocket(session, addr, wake ? &wakeSock : NULL, &wakeAddr, &failed);
		if (failed)
			break;
		if (wake) {
			SaSocketClose(&wakeSock);
			wake = 0;
		}
		if (ret != 0)
			break;

		ret = SaSocketSetSendTimeout(&session->sock, 15);
		if (ret < 0)
			break;
		ret = SaSocketSetRecvTimeout(&session->sock, 15);
		if (ret < 0)
			break;
		precliReaderInit(&session->reader, &session->sock);
		ret = SendSessionRequest(session);
		if (ret >= 0)
			ret = ReceiveSession(session);
	} while (0);

	SaSocketClose(&session->sock);
	if (wake)
		SaSocketClose(&wakeSock);
	if (session->buf != NULL) {
		SaMemFree(session->buf);
		session->buf = NULL;
	}
	return ret;
}

void precliSessionAbort(PrecliSession *session)
{
	if (session->config != NULL) {
		session->aborted = 1;
		SaSocketAbort(&session->sock);
	}
}
