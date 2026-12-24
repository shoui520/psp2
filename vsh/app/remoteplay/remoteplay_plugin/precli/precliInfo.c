/* What a session was asked for and what the PS3 answered. */
#include <std/string.h>
#include "precli.h"

#define INFO_SIZE_MIN		16
#define INFO_WIDTH_MAX		960
#define INFO_HEIGHT_MAX		544

int precliInfoInit(PrecliInfo *info)
{
	sce_paf_memset(info, 0, sizeof(*info));
	return 0;
}

int precliInfoSetHost(PrecliInfo *info, const char *host)
{
	sce_paf_strncpy(info->host, host, sizeof(info->host));
	info->host[sizeof(info->host) - 1] = '\0';
	return 0;
}

const char *precliInfoGetHost(const PrecliInfo *info)
{
	return info->host;
}

int precliInfoSetPort(PrecliInfo *info, uint16_t port)
{
	info->port = port;
	return 0;
}

int precliInfoGetPort(const PrecliInfo *info)
{
	return info->port;
}

int precliInfoSetSessionId(PrecliInfo *info, const char *sessionId)
{
	sce_paf_strncpy(info->sessionId, sessionId, sizeof(info->sessionId));
	info->sessionId[sizeof(info->sessionId) - 1] = '\0';
	return 0;
}

const char *precliInfoGetSessionId(const PrecliInfo *info)
{
	return info->sessionId;
}

void precliInfoSetAddr(PrecliInfo *info, const SceNetSockaddrIn *addr)
{
	sce_paf_memcpy(&info->addr, addr, sizeof(info->addr));
}

const SceNetSockaddrIn *precliInfoGetAddr(const PrecliInfo *info)
{
	return &info->addr;
}

void precliInfoSetAvPorts(PrecliInfo *info, uint16_t videoPort, uint16_t audioPort)
{
	info->videoPort = videoPort;
	info->audioPort = audioPort;
}

void precliInfoGetAvPorts(const PrecliInfo *info, uint16_t *videoPort, uint16_t *audioPort)
{
	*videoPort = info->videoPort;
	*audioPort = info->audioPort;
}

void precliInfoSetVideoCodec(PrecliInfo *info, char codec)
{
	info->videoCodec = codec;
}

void precliInfoSetAudioCodec(PrecliInfo *info, char codec)
{
	info->audioCodec = codec;
}

char precliInfoGetVideoCodec(const PrecliInfo *info)
{
	return info->videoCodec;
}

char precliInfoGetAudioCodec(const PrecliInfo *info)
{
	return info->audioCodec;
}

int precliInfoIsValid(const PrecliInfo *info)
{
	if (info->width < INFO_SIZE_MIN || info->width > INFO_WIDTH_MAX)
		return 0;
	if (info->height < INFO_SIZE_MIN || info->height > INFO_HEIGHT_MAX)
		return 0;
	if (info->videoCodec > PRECLI_VIDEO_M4HD)
		return 0;
	if (info->audioCodec > PRECLI_AUDIO_M4A)
		return 0;
	return 1;
}

int precliInfoGetBitrate(const PrecliInfo *info)
{
	/* by how the PS3 is reached: HD, over Wi-Fi, over a mobile network */
	const int bitrates[3][3] = {
		{ 2500000, 1500000, 512000 },
		{ 512000, 256000, 128000 },
		{ 1000000, 512000, 256000 }
	};
	int level = info->bitrateLevel;

	if (level < 0)
		level = 0;
	else if (level > 2)
		level = 2;

	if (precliInfoGetVideoCodec(info) == PRECLI_VIDEO_M4HD)
		return bitrates[0][level];

	char connectType = info->connectType;
	char mobile = 0;
	SaNetIsMobile(&mobile);
	int network = connectType == PRECLI_CONNECT_INTERNET && mobile == 1 ? 1 : 2;
	return bitrates[network][level];
}

int precliInfoSetNickname(PrecliInfo *info, const char *nickname)
{
	sce_paf_strncpy(info->nickname, nickname, sizeof(info->nickname));
	info->nickname[sizeof(info->nickname) - 1] = '\0';
	return 0;
}
