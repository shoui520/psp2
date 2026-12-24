/* Looks for the registered PS3 on the network, waking it if it sleeps. */
#include <std/string.h>
#include "precli.h"

#define SEARCH_INTERFACE_MAX	10
#define SEARCH_RETRY_MAX	35

/* the PS3's answer to a search */
typedef struct SearchAnswer {
	uint8_t header[10];
	uint8_t mac[6];
	uint8_t body[PRECLI_SEARCH_ANSWER_MAX - 16];
} SearchAnswer;

typedef struct WakePacket {
	uint8_t sync[6];
	uint8_t mac[16][6];
} WakePacket;

static inline int OpenSocket(PrecliSearch *search)
{
	sce_paf_memset(&search->sock, 0, sizeof(search->sock));
	int ret = SaSocketOpen(&search->sock, SA_SOCKET_DATAGRAM);
	if (ret == 0) {
		if (SaSocketSetBroadcast(&search->sock, 1) != 0)
			ret = 1;
		if (ret == 0)
			ret = SaSocketSetRecvTimeout(&search->sock, 1);
	}
	return ret;
}

int precliSearch(PrecliSearch *search, const PrecliRecord *record, const uint8_t *wakeMac,
		 unsigned int *addr)
{
	const char request[4] = { 'S', 'R', 'C', 'H' };
	int num = SEARCH_INTERFACE_MAX;
	unsigned int addrs[SEARCH_INTERFACE_MAX];
	unsigned int masks[SEARCH_INTERFACE_MAX];
	SceNetSockaddrIn sendAddr;
	SceNetSockaddrIn recvAddr;
	unsigned int recvAddrSize;
	SearchAnswer answer;
	WakePacket wake;
	int received;
	int ret;
	int i;

	sce_paf_memset(search, 0, sizeof(*search));
	if (addr != NULL)
		*addr = 0;

	if (wakeMac != NULL) {
		for (i = 0; i < 6; i++)
			wake.sync[i] = 0xFF;
		for (i = 0; i < 16; i++)
			sce_paf_memcpy(wake.mac[i], wakeMac, 6);
	}

	ret = SaNetGetInterfaces(&num, addrs, masks);
	if (ret != 0 || num == 0) {
		ret = PREMO_ERROR_NO_INTERFACE;
	} else {
		sendAddr.sin_family = SCE_NET_AF_INET;
		sendAddr.sin_port = sceNetHtons(PREMO_PORT);

		for (i = 0; i < num; i++) {
			int retry;

			if (addrs[i] == 0 ||
			    (addrs[i] & masks[i]) == __builtin_rev(127u << 24))
				continue;

			sendAddr.sin_addr.s_addr = (addrs[i] & masks[i]) | ~masks[i];
			if (search->aborted)
				break;
			ret = OpenSocket(search);
			if (ret != 0)
				break;

			for (retry = 0; retry < SEARCH_RETRY_MAX; retry++) {
				SaSocketSendTo(&search->sock, request, sizeof(request), NULL,
					       &sendAddr, sizeof(sendAddr));
				if (wakeMac != NULL)
					SaSocketSendTo(&search->sock, &wake, sizeof(wake), NULL,
						       &sendAddr, sizeof(sendAddr));
				if (search->aborted)
					break;

				recvAddrSize = sizeof(recvAddr);
				ret = SaSocketRecvFrom(&search->sock, &answer, sizeof(answer),
						       &received, &recvAddr, &recvAddrSize);
				if (ret == 0) {
					if ((unsigned int)received < PRECLI_SEARCH_ANSWER_MIN ||
					    (record != NULL &&
					     sce_paf_memcmp(record->ps3Mac, answer.mac, 6) != 0))
						ret = PREMO_ERROR_NOT_FOUND;
					else if (addr != NULL)
						*addr = __builtin_rev(recvAddr.sin_addr.s_addr);
				}
				if (ret == 0 || search->aborted)
					break;
			}
			if (retry < SEARCH_RETRY_MAX)
				break;
			SaSocketClose(&search->sock);
		}
	}
	SaSocketClose(&search->sock);
	return ret;
}

int precliSearchAbort(PrecliSearch *search)
{
	search->aborted = 1;
	SaSocketAbort(&search->sock);
	return 0;
}
