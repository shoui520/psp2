/*
 * SceNpImpsUtilityIpc: reads the event messages the NP service queued for a client and gives each
 * to the callback of its kind. Sony's path: vsh/app/common/src/np/impsutility_ipc/
 * np_imps_utility_ipc_message_client.cpp; the process...EventAsyncMsg functions it names are
 * inlined into TryGetIpmiMessages.
 */
#include "../npbasic/npbasic_internal.h"
#include "np_imps_utility_ipc_message_client.h"

#define NP_IMPS_IPC_SOURCE_FILE \
	"W:\\Build\\J01509658\\vsh\\app\\common\\src\\np\\impsutility_ipc\\np_imps_utility_ipc_message_client.cpp"
#define NP_IMPS_IPC_ASSERT_SIZE(size, expected, line, func)				\
	do {										\
		if ((size) != (expected)) {						\
			sceClibPrintf("## ASSERTION FAILURE in %s(%d): %s() \n",	\
				      NP_IMPS_IPC_SOURCE_FILE, line, func);		\
			*(volatile int *)0 = 0;						\
		}									\
	} while (0)

/* is the communication ID missing or all zero */
static inline int isEmptyCommId(const SceNpCommunicationId *commId) __attribute__((always_inline));
static inline int isEmptyCommId(const SceNpCommunicationId *commId)
{
	unsigned char none[12];

	sceClibMemset(none, 0, sizeof(none));
	if (commId == NULL || sceClibMemcmp(none, commId, sizeof(none)) == 0)
		return 1;
	return 0;
}

/* is the communication ID given, and the other one */
static inline bool isSameCommId(const SceNpCommunicationId *commId, const void *other)
	__attribute__((always_inline));
static inline bool isSameCommId(const SceNpCommunicationId *commId, const void *other)
{
	bool same = false;

	if (!isEmptyCommId(commId))
		same = sceClibMemcmp(commId, other, 12) == 0;
	return same;
}

/* the online status a client knows; any other is offline */
static inline int getOnlineStatus(int status) __attribute__((always_inline));
static inline int getOnlineStatus(int status)
{
	switch (status) {
	case 1:
		return 1;
	case 2:
		return 2;
	case 3:
		return 3;
	default:
		return 0;
	}
}

void npImpsUtilityIpcTryGetMessages(int client, const NpImpsUtilityIpcCallbacks *callbacks,
				    const SceNpCommunicationId *commId)
{
	NpImpsUtilityIpcMessage message;
	SceNpBasicGamePresence presence;
	NpBasicClient *ipmi;
	int received;
	int size;
	int result;

	if (client == 0) {
		sceClibPrintf("## ASSERTION FAILURE in %s(%d): %s() \n", NP_IMPS_IPC_SOURCE_FILE, 441,
			      "TryGetIpmiMessages");
		*(volatile int *)0 = 0;
	}
	for (;;) {
		ipmi = SceIpmi_9EE9496B(client);
		result = ipmi->vtbl->receive(ipmi, 0, &message, &received, 1024);
		if (result != 0)
			break;
		size = received;
		switch (message.kind) {
		case 0:
			NP_IMPS_IPC_ASSERT_SIZE(size, 12, 81, "processServiceStateEventAsyncMsg");
			if (callbacks->serviceState != NULL)
				callbacks->serviceState(message.value, *(int *)message.entries, callbacks->serviceStateArg);
			break;
		case 1: {
			void (*callback)(int, void *);
			int status;

			NP_IMPS_IPC_ASSERT_SIZE(size, 8, 101, "processMyOnlineStatusEventAsyncMsg");
			callback = callbacks->myOnlineStatus;
			status = getOnlineStatus(message.value);
			if (callback != NULL)
				callback(status, callbacks->myOnlineStatusArg);
			break;
		}
		case 2:
			NP_IMPS_IPC_ASSERT_SIZE(size, 44, 123, "processFriendListEventAsyncMsg");
			if (callbacks->friendList != NULL)
				callbacks->friendList(message.value, message.entries, callbacks->friendListArg);
			break;
		case 3:
			NP_IMPS_IPC_ASSERT_SIZE(size, 44, 148, "processFriendOnlineStatusEventAsyncMsg");
			if (callbacks->friendOnlineStatus != NULL)
				callbacks->friendOnlineStatus(&message.value, *(int *)&message.commId,
							      callbacks->friendOnlineStatusArg);
			break;
		case 4: {
			void (*callback)(const void *, const SceNpBasicGamePresence *, void *);
			bool same;

			NP_IMPS_IPC_ASSERT_SIZE(size, 532, 213, "processFriendGamePresenceEventAsyncMsg");
			sceClibMemset(&presence, 0, sizeof(presence));
			if (message.detail[12] != 0) {
				same = isSameCommId(commId, &message.commId);
				callback = callbacks->friendGamePresence;
				if (same)
					presence = *(const SceNpBasicGamePresence *)message.body;
				else
					presence.inGamePresence.type = SCE_NP_BASIC_IN_GAME_PRESENCE_TYPE_UNKNOWN;
			} else if (isSameCommId(commId, message.detail)) {
				same = isSameCommId(commId, &message.commId);
				callback = callbacks->friendGamePresence;
				if (same)
					presence = *(const SceNpBasicGamePresence *)message.body;
				else
					presence.inGamePresence.type = SCE_NP_BASIC_IN_GAME_PRESENCE_TYPE_UNKNOWN;
			} else {
				same = isSameCommId(commId, &message.commId);
				callback = callbacks->friendGamePresence;
				if (same)
					presence = *(const SceNpBasicGamePresence *)message.body;
			}
			if (callback != NULL)
				callback(&message.value, &presence, callbacks->friendGamePresenceArg);
			break;
		}
		case 5:
			NP_IMPS_IPC_ASSERT_SIZE(size, 500, 270, "processFriendPartyPresenceEventAsyncMsg");
			if (callbacks->friendPartyPresence != NULL)
				callbacks->friendPartyPresence(&message.value, &message.commId,
							       callbacks->friendPartyPresenceArg);
			break;
		case 6:
			NP_IMPS_IPC_ASSERT_SIZE(size, 568, 314, "processInGameDataMessageEventAsyncMsg");
			if (isSameCommId(commId, &message.commId)) {
				if (callbacks->inGameDataMessage != NULL)
					callbacks->inGameDataMessage(&message.value, message.detail,
								     callbacks->inGameDataMessageArg);
			}
			break;
		case 7:
			NP_IMPS_IPC_ASSERT_SIZE(size, 592, 291, "processFriendGamePresenceDetailEventAsyncMsg");
			if (callbacks->friendGamePresenceDetail != NULL)
				callbacks->friendGamePresenceDetail(&message.value, &message.commId,
								    callbacks->friendGamePresenceDetailArg);
			break;
		case 8:
			NP_IMPS_IPC_ASSERT_SIZE(size, 44, 173, "processBlockListEventAsyncMsg");
			if (callbacks->blockList != NULL)
				callbacks->blockList(message.value, message.entries, callbacks->blockListArg);
			break;
		case 9:
			NP_IMPS_IPC_ASSERT_SIZE(size, 556, 192, "processMyGamePresenceDetailEventAsyncMsg");
			if (callbacks->myGamePresenceDetail != NULL)
				callbacks->myGamePresenceDetail(&message.value, callbacks->myGamePresenceDetailArg);
			break;
		case 10: {
			int state;

			NP_IMPS_IPC_ASSERT_SIZE(size, 52, 343, "processFriendContextEventAsyncMsg");
			state = 0;
			if (!isEmptyCommId(&message.commId)) {
				state = 1;
				if (isSameCommId(commId, &message.commId))
					state = 2;
			}
			if (callbacks->friendContext != NULL)
				callbacks->friendContext(&message.value, state, callbacks->friendContextArg);
			break;
		}
		case 11:
			NP_IMPS_IPC_ASSERT_SIZE(size, 596, 377,
						"processPlatformIdentifiableFriendGamePresenceDetailEventAsyncMsg");
			if (callbacks->platformFriendGamePresenceDetail != NULL)
				callbacks->platformFriendGamePresenceDetail(&message.value, message.platform,
									    &message.commId,
									    callbacks->platformFriendGamePresenceDetailArg);
			break;
		case 12:
			NP_IMPS_IPC_ASSERT_SIZE(size, 464, 400, "processMyPartyPresenceEventAsyncMsg");
			if (callbacks->myPartyPresence != NULL)
				callbacks->myPartyPresence(&message.value, callbacks->myPartyPresenceArg);
			break;
		case 13:
			NP_IMPS_IPC_ASSERT_SIZE(size, 44, 419, "processFriendRequestEventAsyncMsg");
			if (callbacks->friendRequest != NULL)
				callbacks->friendRequest(message.value, message.entries, callbacks->friendRequestArg);
			break;
		default:
			break;
		}
		if (result != 0)
			break;
	}
}
