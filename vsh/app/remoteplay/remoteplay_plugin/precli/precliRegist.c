/* Registers this system with a PS3, whose user reads a number off its screen. */
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "precli.h"

#define REGIST_INTERFACE_MAX	10
#define REGIST_RETRY_MAX	3
#define REGIST_BODY_MAX		3072
#define REGIST_LINE_MAX		2048
#define REGIST_BLOCK_SIZE	16

/* what is in front of a VITA client's request, and where in it the vector goes */
#define REGIST_PREFIX_SIZE	480
#define REGIST_PREFIX_NONCE	284

/* ParseRecord's fields */
#define RECORD_AP_SSID		0x01
#define RECORD_AP_KEY		0x02
#define RECORD_AP_NAME		0x04
#define RECORD_AP_ALL		0x07
#define RECORD_PS3_MAC		0x01
#define RECORD_PS3_NICKNAME	0x02
#define RECORD_KEY_TYPE		0x04
#define RECORD_KEY		0x08
#define RECORD_PS3_ALL		0x0F

/* PREMO-Application-Reason */
#define PS3_ERROR_REGIST_VERSION	((int)0x80029802)
#define PS3_ERROR_REGIST_REQUEST	((int)0x80029804)
#define PS3_ERROR_REGIST_CLIENT		((int)0x80029820)
#define PS3_ERROR_REGIST_CLIENT_TYPE	((int)0x80029821)
#define PS3_ERROR_REGIST_CLIENT_ID	((int)0x80029822)
#define PS3_ERROR_REGIST_FULL		((int)0x8002984F)

int precliRegistInit(PrecliRegist *regist, char mode)
{
	sce_paf_memset(regist, 0, sizeof(*regist));
	regist->mode = mode;
	return 0;
}

/* reads up to MAX bytes in hexadecimal; returns the characters it took */
static int ParseHex(uint8_t *data, const char *text, int max)
{
	const char *pos = text;
	int i;

	for (i = 0; i < max; i++) {
		const char *start = pos;
		int high = start[0];
		int low;

		if (high >= '0' && high <= '9')
			high -= '0';
		else if (high >= 'A' && high <= 'F')
			high -= 'A' - 10;
		else if (high >= 'a' && high <= 'f')
			high -= 'a' - 10;
		else
			break;

		low = start[1];
		pos += 2;
		if (low >= '0' && low <= '9') {
			low -= '0';
		} else if (low >= 'A' && low <= 'F') {
			low -= 'A' - 10;
		} else if (low >= 'a' && low <= 'f') {
			low -= 'a' - 10;
		} else {
			pos = start + 1;
			break;
		}
		*data++ = (high << 4) | low;
	}
	return pos - text;
}

/* copies a line's text, up to MAX characters; returns how far to go on, still in the line */
static inline int ParseText(char *dst, const char *text, int max)
{
	const char *pos = text;
	uint8_t c;

	while ((c = *pos++) >= ' ' && max-- > 0)
		*dst++ = c;
	*dst = '\0';
	return pos - text + 1;
}

static int ParseRecord(const char *text, int size, PrecliRecord *record)
{
	const char *end = text + size;
	int ps3Fields = 0;
	int apFields = 0;
	char c;

	sce_paf_memset(record, 0, sizeof(*record));
	while (text < end) {
		if (sce_paf_strncmp("AP-Ssid: ", text, 9) == 0) {
			text += ParseHex(record->apSsid, text + 9, sizeof(record->apSsid));
			apFields |= RECORD_AP_SSID;
		} else if (sce_paf_strncmp("AP-Key: ", text, 8) == 0) {
			text += ParseHex(record->apKey, text + 8, sizeof(record->apKey));
			apFields |= RECORD_AP_KEY;
		} else if (sce_paf_strncmp("AP-Name: ", text, 9) == 0) {
			text += ParseText(record->apName, text + 9, sizeof(record->apName));
			apFields |= RECORD_AP_NAME;
		} else if (sce_paf_strncmp("PSN-LoginId: ", text, 13) == 0) {
			text += ParseText(record->psnLoginId, text + 13,
					  sizeof(record->psnLoginId));
		} else if (sce_paf_strncmp("PS3-Mac: ", text, 9) == 0) {
			text += ParseHex(record->ps3Mac, text + 9, sizeof(record->ps3Mac));
			ps3Fields |= RECORD_PS3_MAC;
		} else if (sce_paf_strncmp("PS3-Nickname: ", text, 14) == 0) {
			text += ParseText(record->ps3Nickname, text + 14,
					  sizeof(record->ps3Nickname));
			ps3Fields |= RECORD_PS3_NICKNAME;
		} else if (sce_paf_strncmp("PREMO-KeyType: ", text, 15) == 0) {
			int keyType = sce_paf_strtol(text + 15, NULL, 10);

			if (keyType >= 0) {
				record->keyType = keyType;
				ps3Fields |= RECORD_KEY_TYPE;
			}
		} else if (sce_paf_strncmp("PREMO-Key: ", text, 11) == 0) {
			text += ParseHex(record->key, text + 11, sizeof(record->key));
			ps3Fields |= RECORD_KEY;
		}

		do {
			c = *text++;
		} while (c != '\0' && c != '\n');
	}

	if ((apFields == 0 || apFields == RECORD_AP_ALL) && ps3Fields == RECORD_PS3_ALL)
		return 0;
	return PREMO_ERROR_HTTP_RESPONSE;
}

static inline void MakeKey(char mode, const uint8_t *pin, uint8_t *key, uint8_t *nonce)
{
	static const uint8_t phoneKey[16] = {
		0x3a, 0x9d, 0xf3, 0x3b, 0x99, 0xcf, 0x9c, 0x0d,
		0xbf, 0x58, 0x81, 0x12, 0x6c, 0x18, 0x32, 0x64
	};
	static const uint8_t phoneMask[16] = {
		0xfd, 0xc3, 0xf6, 0xa6, 0x4d, 0x2a, 0xba, 0x7a,
		0x38, 0x92, 0x6c, 0xbc, 0x34, 0x31, 0xe1, 0x0e
	};
	static const uint8_t pcKey[16] = {
		0x29, 0x0d, 0xe9, 0x07, 0xe2, 0x3b, 0xe2, 0xfc,
		0x34, 0x08, 0xca, 0x4b, 0xde, 0xe4, 0xaf, 0x3a
	};
	static const uint8_t pcMask[16] = {
		0xf1, 0x16, 0xf0, 0xda, 0x44, 0x2c, 0x06, 0xc2,
		0x45, 0xb1, 0x5e, 0x48, 0xf9, 0x04, 0xe3, 0xe6
	};
	static const uint8_t vitaKey[16] = {
		0x5b, 0x64, 0x40, 0xc5, 0x2e, 0x74, 0xc0, 0x46,
		0x48, 0x72, 0xc9, 0xc5, 0x49, 0x0c, 0x79, 0x04
	};
	static const uint8_t vitaMask[16] = {
		0xec, 0x6d, 0x70, 0x6b, 0x1e, 0x0a, 0x9a, 0x75,
		0x8c, 0xda, 0x78, 0x27, 0x51, 0xa3, 0xc3, 0x7b
	};
	int i;

	if (mode == PRECLI_CLIENT_VITA) {
		for (i = 0; i < REGIST_BLOCK_SIZE; i++) {
			nonce[i] += i + 43;
			nonce[i] ^= vitaMask[i];
		}
		sce_paf_memcpy(key, vitaKey, sizeof(vitaKey));
		for (i = 0; i < 8; i++)
			key[i] ^= pin[i];
	} else if (mode == PRECLI_CLIENT_PHONE) {
		for (i = 0; i < REGIST_BLOCK_SIZE; i++) {
			nonce[i] += i + 37;
			nonce[i] ^= phoneMask[i];
		}
		sce_paf_memcpy(key, phoneKey, sizeof(phoneKey));
		for (i = 0; i < 8; i++)
			key[i] ^= pin[i];
	} else {
		for (i = 0; i < REGIST_BLOCK_SIZE; i++) {
			nonce[i] ^= pcMask[i];
			nonce[i] += i + 40;
		}
		sce_paf_memcpy(key, pcKey, sizeof(pcKey));
		for (i = 0; i < 8; i++)
			key[i + 8] ^= pin[i];
	}
}

/* reads the answer's next line; returns its length */
static inline int ReceiveLine(PrecliRegist *regist, char *line)
{
	char *pos = line;
	int received;

	for (;;) {
		int ret = SaSocketRecv(&regist->sock, pos, 1, &received);
		if (ret != 0 || regist->aborted || received == 0)
			break;
		if (*pos == '\r')
			continue;
		if (*pos == '\n' || *pos == '\0') {
			*pos = '\0';
			break;
		}
		pos++;
	}
	return pos - line;
}

static inline int GetReasonError(int reason)
{
	switch (reason) {
	case PS3_ERROR_REGIST_VERSION:
	case PS3_ERROR_REGIST_REQUEST:
	case PS3_ERROR_REGIST_CLIENT:
	case PS3_ERROR_REGIST_CLIENT_TYPE:
	case PS3_ERROR_REGIST_CLIENT_ID:
		return PREMO_ERROR_REGIST;
	case PS3_ERROR_REGIST_FULL:
		return PREMO_ERROR_REGIST_FULL;
	default:
		return reason;
	}
}

static int Exchange(PrecliRegist *regist, uint64_t pin, unsigned int localAddr, unsigned int addr,
		    PrecliRecord *record, uint8_t *mac)
{
	PrecliClient client;
	SceNetSockaddrIn sockAddr;
	uint8_t pinBytes[8];
	uint8_t key[REGIST_BLOCK_SIZE];
	uint32_t vector[4];
	uint8_t nonce[REGIST_BLOCK_SIZE];
	char macText[16];
	char idText[36];
	char nickname[260];
	char line[REGIST_LINE_MAX];
	char body[REGIST_BODY_MAX];
	char cipher;
	int contentSize = -1;
	int done = 0;
	int transferred;
	int ret;
	int i;

	precliClientInit(&client, regist->mode);

	ret = precliCipherInit(&cipher);
	if (ret != 0)
		return ret;

	do {
		sce_paf_memset(&sockAddr, 0, sizeof(sockAddr));
		sce_paf_memset(key, 0, sizeof(key));
		sce_paf_memset(vector, 0, sizeof(vector));
		sce_paf_memset(nonce, 0, sizeof(nonce));
		for (i = 0; i < 8; i++)
			pinBytes[i] = pin >> (56 - 8 * i);

		sockAddr.sin_family = SCE_NET_AF_INET;
		sockAddr.sin_port = sceNetHtons(PREMO_PORT);
		sockAddr.sin_addr.s_addr = addr;

		ret = SaSocketOpen(&regist->sock, SA_SOCKET_STREAM);
		if (ret < 0)
			break;
		done = 1;
		if (regist->aborted)
			break;
		ret = SaSocketSetSendTimeout(&regist->sock, 15);
		if (ret < 0)
			break;
		ret = SaSocketSetRecvTimeout(&regist->sock, 15);
		if (ret < 0)
			break;
		ret = SaSocketConnect(&regist->sock, &sockAddr, sizeof(sockAddr));
		if (regist->aborted || ret < 0)
			break;

		for (i = 0; i < 6; i++)
			sce_paf_snprintf(&macText[i * 2], 3, "%02x", client.mac[i]);
		macText[12] = '\0';
		for (i = 0; i < 16; i++)
			sce_paf_snprintf(&idText[i * 2], 3, "%02x", client.id[i]);
		idText[32] = '\0';
		ret = SaNetGetNickname(nickname, 256);
		if (ret != 0)
			break;

		char *text = body;
		int prefixSize = 0;
		sce_paf_memset(body, 0, sizeof(body));
		if (regist->mode == PRECLI_CLIENT_VITA) {
			int *random = (int *)body;

			for (i = 0; i < REGIST_PREFIX_SIZE / 4; i++)
				random[i] = precliRandomGet();
			prefixSize = REGIST_PREFIX_SIZE;
			text = body + REGIST_PREFIX_SIZE;
		}
		int textSize = sce_paf_snprintf(text, sizeof(body) - (text - body),
						"Client-Type: %s\r\n"
						"Client-Id: %s\r\n"
						"Client-Mac: %s\r\n"
						"Client-Nickname: %s\r\n",
						client.type, idText, macText, nickname);
		char mode = regist->mode;
		textSize = (textSize + REGIST_BLOCK_SIZE - 1) & ~(REGIST_BLOCK_SIZE - 1);
		int bodySize = prefixSize + textSize;

		precliRandomSeed();
		for (i = 0; i < 4; i++)
			vector[i] = precliRandomGet();
		sce_paf_memcpy(nonce, vector, sizeof(nonce));
		MakeKey(mode, pinBytes, key, nonce);
		precliCipherEncrypt(&cipher, text, textSize, key, vector);

		if (regist->mode == PRECLI_CLIENT_VITA) {
			sce_paf_memcpy(&body[REGIST_PREFIX_NONCE], nonce, sizeof(nonce));
		} else {
			sce_paf_memcpy(&body[bodySize], nonce, sizeof(nonce));
			bodySize += sizeof(nonce);
		}

		int headerSize = sce_paf_snprintf(line, sizeof(line),
						  "POST /sce/premo/regist HTTP/1.1\r\n"
						  "HOST: %d.%d.%d.%d\r\n"
						  "User-Agent: remoteplay\r\n"
						  "Connection: close\r\n"
						  "Content-Length: %d\r\n"
						  "\r\n",
						  localAddr >> 24, (localAddr >> 16) & 0xFF,
						  (localAddr >> 8) & 0xFF, localAddr & 0xFF,
						  bodySize);
		ret = SaSocketSend(&regist->sock, line, headerSize, &transferred);
		if (regist->aborted || ret != 0 || transferred != headerSize)
			break;
		ret = SaSocketSend(&regist->sock, body, bodySize, &transferred);
		if (regist->aborted || ret != 0 || transferred != bodySize)
			break;

		int length = ReceiveLine(regist, line);
		if (length < 0 || regist->aborted)
			break;
		if (sce_paf_strncmp("HTTP/1.1 200 OK", line, length) != 0)
			ret = PREMO_ERROR_REGIST;
		while (ReceiveLine(regist, line) > 0) {
			if (regist->aborted)
				break;
			if (sce_paf_strncmp("Content-Length: ", line, 16) == 0)
				contentSize = sce_paf_strtol(line + 16, NULL, 10);
			else if (sce_paf_strncmp("PREMO-Application-Reason: ", line, 26) == 0)
				ret = GetReasonError(sce_paf_strtol(line + 26, NULL, 16));
		}
		if (regist->aborted || ret != 0)
			break;

		if (contentSize <= 0 || contentSize >= (int)sizeof(body)) {
			ret = PREMO_ERROR_REGIST;
			break;
		}
		int received = 0;
		do {
			ret = SaSocketRecv(&regist->sock, &body[received], contentSize - received,
					   &transferred);
			if (ret != 0)
				break;
			received += transferred;
		} while (received < contentSize);
		if (ret == 0) {
			precliCipherDecrypt(&cipher, body, contentSize, key, vector);
			body[contentSize] = '\0';
			ret = ParseRecord(body, contentSize, record);
			sce_paf_memcpy(mac, client.mac, sizeof(client.mac));
		}
	} while (0);

	if (done)
		SaSocketClose(&regist->sock);
	precliCipherTerm(&cipher);
	return ret;
}

/* finds the PS3 that waits for a registration */
static inline int Search(PrecliRegist *regist, unsigned int *localAddr, unsigned int *addr)
{
	const char request[4] = { 'S', 'R', 'C', '2' };
	int num = REGIST_INTERFACE_MAX;
	int received = 0;
	unsigned int addrs[REGIST_INTERFACE_MAX];
	unsigned int masks[REGIST_INTERFACE_MAX];
	SceNetSockaddrIn sendAddr;
	SceNetSockaddrIn recvAddr;
	unsigned int recvAddrSize;
	char answer[PRECLI_SEARCH_ANSWER_MAX];
	int ret;
	int i;
	int retry;

	ret = SaNetGetInterfaces(&num, addrs, masks);
	if (ret != 0 || num == 0)
		return ret;

	for (i = 0; i < num; i++) {
		if (addrs[i] == 0 ||
		    (addrs[i] & masks[i]) == __builtin_rev(127u << 24))
			continue;

		sce_paf_memset(&regist->sock, 0, sizeof(regist->sock));
		ret = SaSocketOpen(&regist->sock, SA_SOCKET_DATAGRAM);
		if (ret != 0)
			return ret;
		ret = SaSocketSetBroadcast(&regist->sock, 1);
		if (ret != 0)
			return ret;
		ret = SaSocketSetRecvTimeout(&regist->sock, 1);
		if (ret != 0)
			return ret;

		sendAddr.sin_family = SCE_NET_AF_INET;
		sendAddr.sin_port = sceNetHtons(PREMO_PORT);
		sendAddr.sin_addr.s_addr = (addrs[i] & masks[i]) | ~masks[i];
		for (retry = 0; retry < REGIST_RETRY_MAX; retry++) {
			ret = SaSocketSendTo(&regist->sock, request, sizeof(request), NULL,
					     &sendAddr, sizeof(sendAddr));
			if (regist->aborted)
				return ret;
			if (ret == 0) {
				recvAddrSize = sizeof(recvAddr);
				received = 0;
				ret = SaSocketRecvFrom(&regist->sock, answer, sizeof(answer),
						       &received, &recvAddr, &recvAddrSize);
				if (regist->aborted)
					return ret;
				if (ret == 0)
					break;
			}
		}
		if (retry < REGIST_RETRY_MAX)
			break;
		SaSocketClose(&regist->sock);
	}

	if (ret != 0 || (unsigned int)received < PRECLI_SEARCH_ANSWER_MIN ||
	    sce_paf_memcmp(answer, "RES2", 4) != 0)
		return PREMO_ERROR_NOT_FOUND;
	*localAddr = addrs[i];
	*addr = recvAddr.sin_addr.s_addr;
	return ret;
}

int precliRegist(PrecliRegist *regist, unsigned int pin, PrecliRecord *record, uint8_t *mac)
{
	const char *ssidFormat;
	const char *key;
	unsigned int localAddr = 0;
	unsigned int addr = 0;
	int connected = 0;
	char ssid[16];
	int ret;

	/* the PS3 opens an access point named by the number's first half */
	if (regist->mode == PRECLI_CLIENT_PHONE || regist->mode == PRECLI_CLIENT_VITA) {
		ssidFormat = "PS3REGIST_%04d";
		key = "xeRFa3VYDHSfNjE_nA{z>pk2xANqicHqQFvij}0WHz[7kzO2Yynp4o4j}U2";
	} else {
		ssidFormat = "PS3REGPC_%04d";
		key = "RvnpNXP}xS5qOWfj77guV}0lPAS37hzONG7ZHMNBAwM0mKjt1mkUhHjdbyF";
	}
	sce_paf_snprintf(ssid, sizeof(ssid), ssidFormat, pin / 10000);

	ret = SaNetConnect(1, ssid, key, NULL);
	if (ret == 0)
		connected = 1;
	else if (!regist->aborted && ret == PREMO_ERROR_NET_CONNECTION)
		ret = SaNetConnect(0, NULL, NULL, NULL);

	if (ret == 0) {
		ret = Search(regist, &localAddr, &addr);
		SaSocketClose(&regist->sock);
		if (ret == 0)
			ret = Exchange(regist, pin, localAddr, addr, record, mac);
	} else if (ret == PREMO_ERROR_NET_CONNECTION) {
		ret = PREMO_ERROR_REGIST;
	}

	if (connected)
		SaNetDisconnect();
	if (regist->aborted)
		ret = PREMO_ERROR_ABORTED;
	return ret;
}

int precliRegistAbort(PrecliRegist *regist)
{
	regist->aborted = 1;
	SaNetAbort();
	return SaSocketAbort(&regist->sock);
}

void precliRegistTerm(PrecliRegist *regist)
{
}
