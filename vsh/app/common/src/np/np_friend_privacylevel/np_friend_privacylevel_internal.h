/*
 * np_friend_privacylevel_internal.h: internal types, error codes, and declarations for
 * SceNpFriendPrivacyLevel (vs0:sys/external/np_friend_privacylevel.suprx).
 */
#ifndef NP_FRIEND_PRIVACYLEVEL_INTERNAL_H
#define NP_FRIEND_PRIVACYLEVEL_INTERNAL_H

#include <stddef.h>
#include <scetypes.h>
#include <rtc.h>
#include <kernel/threadmgr.h>
#include <libkernel/libkernel.h>
#include <libhttp.h>
#include <libsha1.h>
#include <np/np_common.h>
#include <np/np_error.h>
#include <vsh/app/common/include/np_common/np_common.h>

#define NP_FPL_MAX_CTX				4
#define NP_FPL_STATUS_CACHE_USEC		300000000ULL /* 0x11E1A300 = 5 min */
#define NP_FPL_LOCK_RETRY_DELAY_USEC		100000u
#define NP_FPL_XML_REQ_BUF_SIZE			3072u
#define NP_FPL_XML_RESP_BUF_SIZE		4096u
#define NP_FPL_TICKET_BUF_SIZE			1536u
#define NP_FPL_MAX_STATUS_BODY_SIZE		0x18000u

#define NP_FPL_KERNEL_ERR_LW_MUTEX_BUSY		(-2147418096)	/* 0x80010010 */
#define NP_FPL_HTTP_ERR_ABORTED			(-2143088512)	/* 0x80431080 */
#define NP_FPL_ERR_HTTP_ABORTED_MAPPED		(-2141910516)	/* 0x80550A0C */
#define NP_FPL_ERR_STATUS_UNKNOWN_VALUE		(-2141877242)	/* 0x80558C06 */

/* Privacy level errors (0x80558FA0..0x80558FB8) */
#define NP_FPL_ERR_ABORTED			(-2141876320)	/* 0x80558FA0 */
#define NP_FPL_ERR_ALREADY_INITIALIZED		(-2141876318)	/* 0x80558FA2 */
#define NP_FPL_ERR_BAD_RESPONSE			(-2141876317)	/* 0x80558FA3 */
#define NP_FPL_ERR_BEFORE_SERVICE		(-2141876316)	/* 0x80558FA4 */
#define NP_FPL_ERR_HTTP_EOF			(-2141876315)	/* 0x80558FA5 */
#define NP_FPL_ERR_CTX_MAX			(-2141876314)	/* 0x80558FA6 */
#define NP_FPL_ERR_END_OF_SERVICE		(-2141876313)	/* 0x80558FA7 */
#define NP_FPL_ERR_INTERNAL			(-2141876310)	/* 0x80558FAA */
#define NP_FPL_ERR_INVALID_ARGUMENT		(-2141876309)	/* 0x80558FAB */
#define NP_FPL_ERR_INVALID_ID			(-2141876307)	/* 0x80558FAD */
#define NP_FPL_ERR_OUT_OF_MEMORY		(-2141876306)	/* 0x80558FAE */
#define NP_FPL_ERR_MAINTENANCE			(-2141876305)	/* 0x80558FAF */
#define NP_FPL_ERR_INVALID_LEVEL		(-2141876304)	/* 0x80558FB0 */
#define NP_FPL_ERR_UNKNOWN_LEVEL		(-2141876303)	/* 0x80558FB1 */
#define NP_FPL_ERR_HTTP_400			(-2141876302)	/* 0x80558FB2 */
#define NP_FPL_ERR_HTTP_404			(-2141876301)	/* 0x80558FB3 */
#define NP_FPL_ERR_HTTP_403			(-2141876300)	/* 0x80558FB4 */
#define NP_FPL_ERR_HTTP_405			(-2141876299)	/* 0x80558FB5 */
#define NP_FPL_ERR_HTTP_406			(-2141876298)	/* 0x80558FB6 */
#define NP_FPL_ERR_HTTP_401			(-2141876297)	/* 0x80558FB7 */
#define NP_FPL_ERR_HTTP_OTHER			(-2141876296)	/* 0x80558FB8 */

/* Message setting errors (0x80558FE0..0x80558FF8) */
#define NP_FMS_ERR_ABORTED			(-2141876256)	/* 0x80558FE0 */
#define NP_FMS_ERR_ALREADY_INITIALIZED		(-2141876254)	/* 0x80558FE2 */
#define NP_FMS_ERR_BAD_RESPONSE			(-2141876253)	/* 0x80558FE3 */
#define NP_FMS_ERR_BEFORE_SERVICE		(-2141876252)	/* 0x80558FE4 */
#define NP_FMS_ERR_HTTP_EOF			(-2141876251)	/* 0x80558FE5 */
#define NP_FMS_ERR_CTX_MAX			(-2141876250)	/* 0x80558FE6 */
#define NP_FMS_ERR_END_OF_SERVICE		(-2141876249)	/* 0x80558FE7 */
#define NP_FMS_ERR_INTERNAL			(-2141876246)	/* 0x80558FEA */
#define NP_FMS_ERR_INVALID_ARGUMENT		(-2141876245)	/* 0x80558FEB */
#define NP_FMS_ERR_INVALID_ID			(-2141876243)	/* 0x80558FED */
#define NP_FMS_ERR_OUT_OF_MEMORY		(-2141876242)	/* 0x80558FEE */
#define NP_FMS_ERR_MAINTENANCE			(-2141876241)	/* 0x80558FEF */
#define NP_FMS_ERR_INVALID_SETTING		(-2141876240)	/* 0x80558FF0 */
#define NP_FMS_ERR_HTTP_400			(-2141876238)	/* 0x80558FF2 */
#define NP_FMS_ERR_HTTP_404			(-2141876237)	/* 0x80558FF3 */
#define NP_FMS_ERR_HTTP_403			(-2141876236)	/* 0x80558FF4 */
#define NP_FMS_ERR_HTTP_405			(-2141876235)	/* 0x80558FF5 */
#define NP_FMS_ERR_HTTP_406			(-2141876234)	/* 0x80558FF6 */
#define NP_FMS_ERR_HTTP_401			(-2141876233)	/* 0x80558FF7 */
#define NP_FMS_ERR_HTTP_OTHER			(-2141876232)	/* 0x80558FF8 */

typedef struct NpFplAllocator {
	void *(*allocFunc)(SceSize size);
	void (*freeFunc)(void *ptr);
} NpFplAllocator;

typedef struct NpFplAccountInfo {
	char onlineId[22];			/* +0x00 */
	char countryCode[2];			/* +0x16 */
	SceUInt8 rawFields[0xC0];		/* +0x18..+0xD7 */
	char serviceDomain[0xF8];		/* +0xD8..+0x1CF */
} NpFplAccountInfo;

typedef struct NpFplStatusCache {
	SceUInt32 updateStatus;			/* +0x00 */
	SceUInt32 viewStatus;			/* +0x04 */
	SceRtcTick lastCheckedTick;		/* +0x08 */
} NpFplStatusCache;

typedef struct NpFplContext {
	SceUInt8 inUse;				/* +0x00 */
	SceUInt8 padAfterInUse[3];
	SceInt32 refCount;			/* +0x04 */
	int httpTemplateId;			/* +0x08 */
	int httpConnId;				/* +0x0C */
	int httpReqId;				/* +0x10 */
	SceUInt32 padBeforeContentLen;		/* +0x14 */
	SceUInt64 contentLength;		/* +0x18 */
	SceSize bytesRead;			/* +0x20 */
	SceUInt32 reservedWord;			/* +0x24 */
	int npTicketReqId;			/* +0x28 */
	int statusTransId;			/* +0x2C */
	SceUInt8 aborted;			/* +0x30 */
	SceUInt8 padTail[7];			/* +0x31..+0x37 */
} NpFplContext;

typedef struct NpFplMessageSetting {
	SceInt32 type1Val;			/* +0x00 */
	SceInt32 type2Val;			/* +0x04 */
	SceInt32 type10Val;			/* +0x08 */
	SceInt32 type11Val;			/* +0x0C */
	SceUInt8 fieldMask;			/* +0x10 */
	SceUInt8 padTail[3];
} NpFplMessageSetting;

typedef struct NpFplStatusNode {
	SceUInt16 reservedHeader[3];		/* +0x00..+0x05 */
	SceUInt16 kind;				/* +0x06: 0=update, 1=view */
	SceInt32 status;			/* +0x08: 1=before, 2=end, 3=alive, 4=maintenance */
	struct NpFplStatusNode *next;		/* +0x0C */
} NpFplStatusNode;

/* ScePafStdc imports */
extern void *sce_paf_memcpy(void *dst, const void *src, size_t n);
extern void *sce_paf_memset(void *dst, int c, size_t n);
extern int sce_paf_snprintf(char *buf, size_t size, const char *fmt, ...);
extern int sce_paf_atoi(const char *str);
extern int sce_paf_strcmp(const char *a, const char *b);
extern char *sce_paf_strncat(char *dst, const char *src, size_t n);
extern size_t sce_paf_strlen(const char *s);
extern long long sce_paf_strtoll(const char *nptr, char **endptr, int base);

/* SceNpManager internal ticket / account info imports */
extern int SceNpManager_8D7981D4(void);
extern int SceNpManager_7CE94530(int reqId, void *buf, SceSize *size);
extern int SceNpManager_2FE3625C(int reqId, void *accountInfo, void *extra);
extern int SceNpManager_80036A44(int reqId);
extern int SceNpManager_29C9B8A5(int reqId);

/* status_client.c */
int statusClientInit(const NpFplAllocator *alloc);
int statusClientTerm(void);
int statusClientCreate(const void *onlineId);
int statusClientSetEnvAndCountry(const void *onlineId, const char *env, const char *country);
int statusClientCreateTransaction(const void *onlineId, int reqType, void *optArg);
int statusClientAbortTransaction(int transId);
int statusClientDestroyTransaction(int transId);
int statusClientFetchFriendListStatus(int transId, NpFplStatusNode **listOut);

/* Exported SceNpFriendPrivacyLevel APIs */
int SceNpFriendPrivacyLevel_9AB5E611(const NpFplAllocator *alloc);
int SceNpFriendPrivacyLevel_553802EA(int *ctxIdOut);
int SceNpFriendPrivacyLevel_0DBE63D7(int ctxId);
int SceNpFriendPrivacyLevel_75AD3F62(int ctxId);
int SceNpFriendPrivacyLevel_0FCF5624(int ctxId, int *levelOut);
int SceNpFriendPrivacyLevel_FC331519(int ctxId, int level);
int SceNpFriendPrivacyLevel_4FCC8C4F(void);
int SceNpFriendPrivacyLevel_CAE56596(int *isInitOut);

int SceNpFriendPrivacyLevel_930AE1C5(const NpFplAllocator *alloc);
int SceNpFriendPrivacyLevel_2084754C(int *ctxIdOut);
int SceNpFriendPrivacyLevel_7329E546(int ctxId);
int SceNpFriendPrivacyLevel_CA5CCFC3(int ctxId);
int SceNpFriendPrivacyLevel_A6A29020(int ctxId, NpFplMessageSetting *settingOut);
int SceNpFriendPrivacyLevel_E1CBA890(int ctxId, const NpFplMessageSetting *setting);
int SceNpFriendPrivacyLevel_5F889D6B(void);
int SceNpFriendPrivacyLevel_FBD597C5(int *isInitOut);

#endif /* NP_FRIEND_PRIVACYLEVEL_INTERNAL_H */
