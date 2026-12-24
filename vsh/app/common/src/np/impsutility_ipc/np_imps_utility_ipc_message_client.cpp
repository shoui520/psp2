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
	int empty;

	sceClibMemset(none, 0, sizeof(none));
	empty = 0;
	if (commId == NULL || sceClibMemcmp(none, commId, sizeof(none)) == 0)
		empty = 1;
	return empty;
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

static inline void processServiceStateEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks) __attribute__((always_inline));
static inline void processServiceStateEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks)
{
	NP_IMPS_IPC_ASSERT_SIZE(size, 12, 81, "processServiceStateEventAsyncMsg");
	if (callbacks->serviceState != NULL)
		callbacks->serviceState(message->value, *(int *)message->entries, callbacks->serviceStateArg);
}

static inline void processMyOnlineStatusEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks) __attribute__((always_inline));
static inline void processMyOnlineStatusEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks)
{
	void (*callback)(int, void *);
	int status;

	NP_IMPS_IPC_ASSERT_SIZE(size, 8, 101, "processMyOnlineStatusEventAsyncMsg");
	callback = callbacks->myOnlineStatus;
	status = getOnlineStatus(message->value);
	if (callback != NULL)
		callback(status, callbacks->myOnlineStatusArg);
}

static inline void processFriendListEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks) __attribute__((always_inline));
static inline void processFriendListEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks)
{
	NP_IMPS_IPC_ASSERT_SIZE(size, 44, 123, "processFriendListEventAsyncMsg");
	if (callbacks->friendList != NULL)
		callbacks->friendList(message->value, message->entries, callbacks->friendListArg);
}

static inline void processFriendOnlineStatusEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks) __attribute__((always_inline));
static inline void processFriendOnlineStatusEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks)
{
	NP_IMPS_IPC_ASSERT_SIZE(size, 44, 148, "processFriendOnlineStatusEventAsyncMsg");
	if (callbacks->friendOnlineStatus != NULL)
		callbacks->friendOnlineStatus(&message->value, *(int *)&message->commId,
					      callbacks->friendOnlineStatusArg);
}

static inline void processFriendGamePresenceEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks, const SceNpCommunicationId *commId) __attribute__((always_inline));
static inline void processFriendGamePresenceEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks, const SceNpCommunicationId *commId)
{
	SceNpBasicGamePresence presence;
	void (*callback)(const void *, const SceNpBasicGamePresence *, void *);
	bool same;

	NP_IMPS_IPC_ASSERT_SIZE(size, 532, 213, "processFriendGamePresenceEventAsyncMsg");
	sceClibMemset(&presence, 0, sizeof(presence));
	if (message->detail[12] != 0) {
		same = isSameCommId(commId, &message->commId);
		callback = callbacks->friendGamePresence;
		if (same)
			presence = *(const SceNpBasicGamePresence *)message->body;
		else
			presence.inGamePresence.type = SCE_NP_BASIC_IN_GAME_PRESENCE_TYPE_UNKNOWN;
	} else if (isSameCommId(commId, message->detail)) {
		same = isSameCommId(commId, &message->commId);
		callback = callbacks->friendGamePresence;
		if (same)
			presence = *(const SceNpBasicGamePresence *)message->body;
		else
			presence.inGamePresence.type = SCE_NP_BASIC_IN_GAME_PRESENCE_TYPE_UNKNOWN;
	} else {
		same = isSameCommId(commId, &message->commId);
		callback = callbacks->friendGamePresence;
		if (same)
			presence = *(const SceNpBasicGamePresence *)message->body;
	}
	if (callback != NULL)
		callback(&message->value, &presence, callbacks->friendGamePresenceArg);
}

static inline void processFriendPartyPresenceEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks) __attribute__((always_inline));
static inline void processFriendPartyPresenceEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks)
{
	NP_IMPS_IPC_ASSERT_SIZE(size, 500, 270, "processFriendPartyPresenceEventAsyncMsg");
	if (callbacks->friendPartyPresence != NULL)
		callbacks->friendPartyPresence(&message->value, &message->commId,
					       callbacks->friendPartyPresenceArg);
}

static inline void processInGameDataMessageEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks, const SceNpCommunicationId *commId) __attribute__((always_inline));
static inline void processInGameDataMessageEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks, const SceNpCommunicationId *commId)
{
	NP_IMPS_IPC_ASSERT_SIZE(size, 568, 314, "processInGameDataMessageEventAsyncMsg");
	if (isSameCommId(commId, &message->commId)) {
		if (callbacks->inGameDataMessage != NULL)
			callbacks->inGameDataMessage(&message->value, message->detail,
						     callbacks->inGameDataMessageArg);
	}
}

static inline void processFriendGamePresenceDetailEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks) __attribute__((always_inline));
static inline void processFriendGamePresenceDetailEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks)
{
	NP_IMPS_IPC_ASSERT_SIZE(size, 592, 291, "processFriendGamePresenceDetailEventAsyncMsg");
	if (callbacks->friendGamePresenceDetail != NULL)
		callbacks->friendGamePresenceDetail(&message->value, &message->commId,
						    callbacks->friendGamePresenceDetailArg);
}

static inline void processBlockListEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks) __attribute__((always_inline));
static inline void processBlockListEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks)
{
	NP_IMPS_IPC_ASSERT_SIZE(size, 44, 173, "processBlockListEventAsyncMsg");
	if (callbacks->blockList != NULL)
		callbacks->blockList(message->value, message->entries, callbacks->blockListArg);
}

static inline void processMyGamePresenceDetailEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks) __attribute__((always_inline));
static inline void processMyGamePresenceDetailEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks)
{
	NP_IMPS_IPC_ASSERT_SIZE(size, 556, 192, "processMyGamePresenceDetailEventAsyncMsg");
	if (callbacks->myGamePresenceDetail != NULL)
		callbacks->myGamePresenceDetail(&message->value, callbacks->myGamePresenceDetailArg);
}

static inline void processFriendContextEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks, const SceNpCommunicationId *commId) __attribute__((always_inline));
static inline void processFriendContextEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks, const SceNpCommunicationId *commId)
{
	const SceNpCommunicationId *id;
	int state;

	NP_IMPS_IPC_ASSERT_SIZE(size, 52, 343, "processFriendContextEventAsyncMsg");
	id = &message->commId;
	state = 0;
	if (!isEmptyCommId(id)) {
		state = 1;
		if (isSameCommId(commId, id))
			state = 2;
	}
	if (callbacks->friendContext != NULL)
		callbacks->friendContext(&message->value, state, callbacks->friendContextArg);
}

static inline void processPlatformIdentifiableFriendGamePresenceDetailEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks) __attribute__((always_inline));
static inline void processPlatformIdentifiableFriendGamePresenceDetailEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks)
{
	NP_IMPS_IPC_ASSERT_SIZE(size, 596, 377,
				"processPlatformIdentifiableFriendGamePresenceDetailEventAsyncMsg");
	if (callbacks->platformFriendGamePresenceDetail != NULL)
		callbacks->platformFriendGamePresenceDetail(&message->value, message->platform,
							    &message->commId,
							    callbacks->platformFriendGamePresenceDetailArg);
}

static inline void processMyPartyPresenceEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks) __attribute__((always_inline));
static inline void processMyPartyPresenceEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks)
{
	NP_IMPS_IPC_ASSERT_SIZE(size, 464, 400, "processMyPartyPresenceEventAsyncMsg");
	if (callbacks->myPartyPresence != NULL)
		callbacks->myPartyPresence(&message->value, callbacks->myPartyPresenceArg);
}

static inline void processFriendRequestEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks) __attribute__((always_inline));
static inline void processFriendRequestEventAsyncMsg(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks)
{
	NP_IMPS_IPC_ASSERT_SIZE(size, 44, 419, "processFriendRequestEventAsyncMsg");
	if (callbacks->friendRequest != NULL)
		callbacks->friendRequest(message->value, message->entries, callbacks->friendRequestArg);
}

/* gives a message to the function of its kind */
static inline void dispatchMessage(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks, const SceNpCommunicationId *commId) __attribute__((always_inline));
static inline void dispatchMessage(const NpImpsUtilityIpcMessage *message, int size,
	const NpImpsUtilityIpcCallbacks *callbacks, const SceNpCommunicationId *commId)
{
	switch (message->kind) {
	case 0:
		processServiceStateEventAsyncMsg(message, size, callbacks);
		break;
	case 1:
		processMyOnlineStatusEventAsyncMsg(message, size, callbacks);
		break;
	case 2:
		processFriendListEventAsyncMsg(message, size, callbacks);
		break;
	case 3:
		processFriendOnlineStatusEventAsyncMsg(message, size, callbacks);
		break;
	case 4:
		processFriendGamePresenceEventAsyncMsg(message, size, callbacks, commId);
		break;
	case 5:
		processFriendPartyPresenceEventAsyncMsg(message, size, callbacks);
		break;
	case 6:
		processInGameDataMessageEventAsyncMsg(message, size, callbacks, commId);
		break;
	case 7:
		processFriendGamePresenceDetailEventAsyncMsg(message, size, callbacks);
		break;
	case 8:
		processBlockListEventAsyncMsg(message, size, callbacks);
		break;
	case 9:
		processMyGamePresenceDetailEventAsyncMsg(message, size, callbacks);
		break;
	case 10:
		processFriendContextEventAsyncMsg(message, size, callbacks, commId);
		break;
	case 11:
		processPlatformIdentifiableFriendGamePresenceDetailEventAsyncMsg(message, size, callbacks);
		break;
	case 12:
		processMyPartyPresenceEventAsyncMsg(message, size, callbacks);
		break;
	case 13:
		processFriendRequestEventAsyncMsg(message, size, callbacks);
		break;
	default:
		break;
	}
}

void npImpsUtilityIpcTryGetMessages(int client, const NpImpsUtilityIpcCallbacks *callbacks,
				    const SceNpCommunicationId *commId)
{
	NpImpsUtilityIpcMessage message;
	NpBasicClient *ipmi;
	int received;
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
		dispatchMessage(&message, received, callbacks, commId);
		if (result != 0)
			break;
	}
}
