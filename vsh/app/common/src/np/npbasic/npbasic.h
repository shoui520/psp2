/*
 * npbasic.h: shared internal SceNpBasic presence structures used by
 * SceNpBasic (vsh/app/common/src/np/npbasic) and VSH clients.
 */
#ifndef NPBASIC_H
#define NPBASIC_H

#include <scetypes.h>
#include <np/np_common.h>
#include <np/np_basic.h>

/* the record the service answers a presence or own-information request with (1016 bytes) */
typedef struct NpBasicPresenceTail {
	int data[115];
} NpBasicPresenceTail;

typedef struct NpBasicPresenceRecord {
	unsigned char header[12];
	char title[SCE_NP_BASIC_TITLE_SIZE_MAX];
	SceNpCommunicationId friendCommId;
	SceNpCommunicationId commId;
	unsigned char block[48];
	SceNpCommunicationId extraCommId;
	SceNpBasicInGamePresence inGamePresence;
	NpBasicPresenceTail tail;
} NpBasicPresenceRecord;

/* what the friend information exports give back (552 bytes) */
typedef struct NpBasicFriendInfo {
	SceSize size;
	SceNpCommunicationId friendCommId;
	unsigned char block[48];
	SceNpCommunicationId commId;
	SceNpCommunicationId extraCommId;
	SceNpBasicGamePresence gamePresence;
} NpBasicFriendInfo;

typedef struct NpBasicJgaEvent {
	int type;
	int requestId;
	const void *peer;
	const void *self;
	const void *data;
	int dataSize;
} NpBasicJgaEvent;

typedef void (*NpBasicJgaCallback)(const NpBasicJgaEvent *event);

extern int npBasicJgaStart(NpBasicJgaCallback callback);
extern int npBasicJgaStop(void);
extern int npBasicJgaSendMessage(int requestId, const SceNpId *self, const SceNpId *peer, const void *data,
				 SceSize dataSize);
extern int npBasicJgaPoll(void);

#endif /* NPBASIC_H */
