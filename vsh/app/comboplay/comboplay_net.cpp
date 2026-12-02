/*
 * SceComboPlay LAN discovery protocol and Net/HTTP/BGDL initialization
 * (0x81002060..0x8100293B).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/string.h>
#include <libkernel/libkernel.h>
#include "comboplay.h"

struct SceNetInitParam {
	void *memory;
	int size;
	int flags;
};

struct SceNetSockaddr {
	uint8_t sa_len;
	uint8_t sa_family;
	char sa_data[14];
};

struct SceNetSockaddrIn {
	uint8_t sin_len;
	uint8_t sin_family;
	uint16_t sin_port;
	uint32_t sin_addr;
	char sin_zero[8];
};

extern "C" {
int sceNetInit(SceNetInitParam *param);
int sceNetTerm(void);
int sceNetSocket(const char *name, int domain, int type, int protocol);
int sceNetSocketClose(int s);
int sceNetSetsockopt(int s, int level, int optname, const void *optval, uint32_t optlen);
int sceNetSendto(int s, const void *msg, uint32_t len, int flags,
		 const SceNetSockaddr *to, uint32_t tolen);
int sceNetRecvfrom(int s, void *buf, uint32_t len, int flags,
		   SceNetSockaddr *from, uint32_t *fromlen);
uint16_t sceNetHtons(uint16_t host16);
const char *sceNetInetNtop(int af, const void *src, char *dst, uint32_t size);
int sceNetCtlInit(void);
void sceNetCtlTerm(void);
int sceHttpInit(uint32_t poolSize);
int sceHttpTerm(void);
}

using namespace paf;

namespace {

enum {
	COMBOPLAY_AF_INET          = 2,
	COMBOPLAY_SOCK_DGRAM       = 2,
	COMBOPLAY_SOL_SOCKET       = 0xFFFF,
	COMBOPLAY_SO_BROADCAST     = 0x0020,
	COMBOPLAY_SO_RCVTIMEO      = 0x1006,
	COMBOPLAY_SO_NBIO          = 0x1100,
	COMBOPLAY_MSG_DONTWAIT     = 0x80,
	COMBOPLAY_DISCOVERY_PORT   = 9294,
	COMBOPLAY_NET_MEM_SIZE     = 0x4000,
	COMBOPLAY_HTTP_POOL_SIZE   = 0xA000,
	COMBOPLAY_RECV_TIMEOUT_US  = 500000,
	COMBOPLAY_ALL_FIELDS_MASK  = 0x7F
};

static const int s_sockOptEnable = 1;
static const int s_sockRecvTimeoutUs = COMBOPLAY_RECV_TIMEOUT_US;
static const char s_searchMagic[4] = { 'S', 'R', 'C', '3' };
static const char s_responseMagic[4] = { 'F', 'I', 'N', '3' };

static uint8_t s_netMemory[COMBOPLAY_NET_MEM_SIZE];

} /* namespace */

/* 0x81002060 */
int ComboPlayDiscovery::Open()
{
	int sock = sceNetSocket("PAF_socket_t", COMBOPLAY_AF_INET, COMBOPLAY_SOCK_DGRAM, 0);
	m_socket = sock;
	if (sock < 0)
		return sock;

	int ret = sceNetSetsockopt(sock, COMBOPLAY_SOL_SOCKET, COMBOPLAY_SO_NBIO,
				   &s_sockOptEnable, sizeof(s_sockOptEnable));
	if (ret < 0)
		return ret;

	ret = sceNetSetsockopt(m_socket, COMBOPLAY_SOL_SOCKET, COMBOPLAY_SO_BROADCAST,
			       &s_sockOptEnable, sizeof(s_sockOptEnable));
	if (ret < 0)
		return ret;

	ret = sceNetSetsockopt(m_socket, COMBOPLAY_SOL_SOCKET, COMBOPLAY_SO_RCVTIMEO,
			       &s_sockRecvTimeoutUs, sizeof(s_sockRecvTimeoutUs));
	if (ret < 0)
		return ret;

	return 0;
}

/* 0x810020DE */
int ComboPlayDiscovery::Close()
{
	int ret = sceNetSocketClose(m_socket);
	return (ret >= 0) ? 0 : ret;
}

/* 0x810020F0 */
int ComboPlayDiscovery::SendSearch()
{
	SceNetSockaddrIn dst;
	sce_paf_memset(&dst, 0, sizeof(dst));
	dst.sin_len = sizeof(dst);
	dst.sin_family = COMBOPLAY_AF_INET;
	dst.sin_port = sceNetHtons(COMBOPLAY_DISCOVERY_PORT);
	dst.sin_addr = 0xFFFFFFFFU;

	int ret = sceNetSendto(m_socket, s_searchMagic, sizeof(s_searchMagic),
			       COMBOPLAY_MSG_DONTWAIT,
			       reinterpret_cast<const SceNetSockaddr *>(&dst), sizeof(dst));
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100215E */
int ComboPlayDiscovery::ParseResponse(const SceNetSockaddr *from, const uint8_t *payload,
				      int payloadLen)
{
	const SceNetSockaddrIn *fromIn = reinterpret_cast<const SceNetSockaddrIn *>(from);
	uint32_t addr = fromIn->sin_addr;
	char ipBuf[16];
	string ipStr(sceNetInetNtop(COMBOPLAY_AF_INET, &addr, ipBuf, sizeof(ipBuf)));

	char baseUrl[32];
	sceClibSnprintf(baseUrl, 29, "http://%s:%d", ipStr.c_str(), COMBOPLAY_DISCOVERY_PORT);

	string basePath;
	string pkgPath;
	string sigPath;
	string iconPath;
	uint32_t seenMask = 0;
	int parseErr = 0;

	while (payloadLen >= 4) {
		uint32_t tag = (static_cast<uint32_t>(payload[0]) << 8) | payload[1];
		int fieldLen = (static_cast<int>(payload[2]) << 8) | payload[3];
		uint32_t copyLen = static_cast<uint32_t>((payloadLen > fieldLen) ? fieldLen : payloadLen);
		const char *data = reinterpret_cast<const char *>(payload + 4);

		switch (tag) {
		case 0:
			if (copyLen < 2)
				parseErr = COMBOPLAY_ERR_NET_TRY_AGAIN;
			else if (payload[4] != 0)
				parseErr = COMBOPLAY_ERR_NEED_SYSTEM_UPDATE;
			break;
		case 1:
			basePath.assign(data, copyLen);
			break;
		case 2:
			pkgPath.assign(data, copyLen);
			break;
		case 3:
			sigPath.assign(data, copyLen);
			break;
		case 4:
			iconPath.assign(data, copyLen);
			break;
		case 5:
			m_titleName.assign(data, copyLen);
			break;
		case 6:
			m_titleId.assign(data, copyLen);
			break;
		default:
			break;
		}

		if (tag < 32)
			seenMask |= (1U << tag);
		payloadLen -= fieldLen + 4;
		payload += fieldLen + 4;
	}

	if (payloadLen != 0 || (seenMask & COMBOPLAY_ALL_FIELDS_MASK) != COMBOPLAY_ALL_FIELDS_MASK)
		return COMBOPLAY_ERR_NET_TRY_AGAIN;

	if (parseErr < 0)
		return parseErr;

	m_sigUrl = string(baseUrl) + basePath + sigPath;
	m_iconUrl = string(baseUrl) + iconPath;
	m_pkgUrl = string(baseUrl) + basePath + pkgPath;
	return 0;
}

/* 0x810027C8 */
int ComboPlayDiscovery::ReceiveResponse()
{
	SceNetSockaddr from;
	uint32_t fromLen = sizeof(from);
	uint8_t buf[1500];

	int ret = sceNetRecvfrom(m_socket, buf, sizeof(buf), COMBOPLAY_MSG_DONTWAIT,
				 &from, &fromLen);
	if (ret < 0)
		return ret;

	int payloadLen = ret - static_cast<int>(sizeof(s_responseMagic));
	if (payloadLen < 0 || sceClibMemcmp(buf, s_responseMagic, sizeof(s_responseMagic)) != 0)
		return COMBOPLAY_ERR_NET_TRY_AGAIN;

	return ParseResponse(&from, buf + sizeof(s_responseMagic), payloadLen);
}

/* 0x81002848 */
int ComboPlayServiceInit()
{
	ComboPlayBgdlConnectParam param;
	sce_paf_memset(&param, 0, sizeof(param));
	param.budgetMode = 0;

	int ret = ComboPlayHttpInit();
	if (ret < 0)
		return ret;
	ret = ComboPlayBgdlInit(&param);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100288E */
int ComboPlayServiceTerm()
{
	int ret = ComboPlayBgdlTerm();
	if (ret < 0)
		return ret;
	ret = ComboPlayHttpTerm();
	return (ret >= 0) ? 0 : ret;
}

/* 0x810028A8 */
__attribute__((noinline)) int ComboPlayHttpInit()
{
	int ret = ComboPlayNetInit();
	if (ret < 0)
		return ret;
	ret = sceHttpInit(COMBOPLAY_HTTP_POOL_SIZE);
	return (ret >= 0) ? 0 : ret;
}

/* 0x810028C4 */
__attribute__((noinline)) int ComboPlayHttpTerm()
{
	int ret = sceHttpTerm();
	if (ret < 0)
		return ret;
	ret = ComboPlayNetTerm();
	return (ret >= 0) ? 0 : ret;
}

/* 0x810028DC */
__attribute__((noinline)) int ComboPlayNetInit()
{
	SceNetInitParam param;
	param.memory = s_netMemory;
	param.size = sizeof(s_netMemory);
	param.flags = 0;

	int ret = sceNetInit(&param);
	if (ret < 0)
		return ret;
	ret = sceNetCtlInit();
	return (ret >= 0) ? 0 : ret;
}

/* 0x81002928 */
__attribute__((noinline)) int ComboPlayNetTerm()
{
	sceNetCtlTerm();
	int ret = sceNetTerm();
	return (ret >= 0) ? 0 : ret;
}
