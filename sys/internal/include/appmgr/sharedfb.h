/* SceAppMgr's shared framebuffer (sharedfb.c): its records and its exports. */
#pragma once

#include <scetypes.h>

/* SceSharedFb errors (names inferred from sharedfb.c; no SDK header names them) */
#define SCE_SHARED_FB_ERROR_ALREADY_CREATED	(-2145386494)	/* 0x80200002 */
#define SCE_SHARED_FB_ERROR_TOO_MANY_CLIENTS	(-2145386493)	/* 0x80200003 */
#define SCE_SHARED_FB_ERROR_INVALID_ID		(-2145386492)	/* 0x80200004 */
#define SCE_SHARED_FB_ERROR_NOT_RENDERING	(-2145386491)	/* 0x80200005 */
#define SCE_SHARED_FB_ERROR_UPDATE_DONE		(-2145386490)	/* 0x80200006 */
#define SCE_SHARED_FB_ERROR_INVALID_ARGUMENT	(-2145386489)	/* 0x80200007 */
#define SCE_SHARED_FB_ERROR_INVALID_STATE	(-2145386488)	/* 0x80200008 */

/*
 * A shared framebuffer's information, kept in its port: the framebuffer the creator allocated,
 * then the record sceSharedFbUpdateProcessBegin copies from its caller.
 */
typedef struct SharedFbInfo {
	void *base;
	int size;
	unsigned char update[64];
	signed char vsync;
	unsigned char reserved[15];
} SharedFbInfo;

_Static_assert(sizeof(SharedFbInfo) == 0x58, "SharedFb information");

typedef struct SceSharedFbCreate {
	SceSize AllocMemSize;
	unsigned int creationArgument;
	unsigned char reserved[16];
} SceSharedFbCreate;

_Static_assert(sizeof(SceSharedFbCreate) == 24, "SharedFb creation parameter ABI");

SceUID sceSharedFbCreate(int index, const SceSharedFbCreate *param);
SceUID _sceSharedFbOpen(int index, SceUInt32 sdkVersion);
int sceSharedFbClose(SceUID fbId);
int sceSharedFbBegin(SceUID fbId, SharedFbInfo *info);
int sceSharedFbEnd(SceUID fbId);
int sceSharedFbGetInfo(SceUID fbId, SharedFbInfo *info);

int sceSharedFbDelete(SceUID fbId);
int sceSharedFbGetRenderingInfo(SceUID processId);
int sceSharedFbGetShellRenderPort(void);
int sceSharedFbUpdateProcess(void);
int sceSharedFbUpdateProcessBegin(SceUID fbId, const void *info, unsigned int *processCount);
int sceSharedFbUpdateProcessEnd(void);
