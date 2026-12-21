/*
 * np_oauth_internal.h
 * Internal declarations for SceNpOAuth VSH server subsystem
 * (3.650.011-CEX: 0x813A72A8..0x813A9EA0).
 */
#ifndef VSH_APP_SHELL_SRC_NP_OAUTH_INTERNAL_H
#define VSH_APP_SHELL_SRC_NP_OAUTH_INTERNAL_H

#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <libkernel/libkernel.h>
#include <rtc.h>

#define NP_OAUTH_ERROR_INVALID_ARGUMENT		(-2141913085)	/* 0x80550003 */
#define NP_OAUTH_ERROR_NOT_INITIALIZED		(-2141873151)	/* 0x80559C01 */
#define NP_OAUTH_ERROR_INVALID_STATE		(-2141873150)	/* 0x80559C02 */
#define NP_OAUTH_ERROR_OUT_OF_MEMORY		(-2141873149)	/* 0x80559C03 */
#define NP_OAUTH_ERROR_BUFFER_TOO_SMALL		(-2141873148)	/* 0x80559C04 */
#define NP_OAUTH_ERROR_INVALID_RESPONSE		(-2141873147)	/* 0x80559C05 */
#define NP_OAUTH_ERROR_ABORTED			(-2141873146)	/* 0x80559C06 */
#define NP_OAUTH_ERROR_SIGNED_OUT		(-2141873145)	/* 0x80559C07 */
#define NP_OAUTH_ERROR_INVALID_HANDLE		(-2141873144)	/* 0x80559C08 */
#define NP_OAUTH_ERROR_INVALID_TOKEN		(-2099244987)	/* 0x82E01045 */

struct NpOAuthAllocatorVtbl {
	void *(*alloc)(SceSize size, void *userCtx);	/* +0x00 */
	void *(*realloc)(void *ptr, SceSize size, void *userCtx); /* +0x04 */
	void (*free)(void *ptr, void *userCtx);		/* +0x08 */
	void *userCtx;					/* +0x0C */
};

struct NpOAuthContext {
	NpOAuthAllocatorVtbl *alloc;			/* +0x00 */
	int netCallbackId;				/* +0x04 */
	int accountCallbackId;				/* +0x08 */
	int httpTmplId;					/* +0x0C */
	const char *clientId;				/* +0x10 */
	const char *clientSecret;			/* +0x14 */
	SceKernelLwMutexWork *mutex;			/* +0x18 */
};

/* sizeof(NpOAuthRequest) == 0x2C */
struct NpOAuthRequest {
	SceUInt32 id;					/* +0x00 */
	SceUInt32 running;				/* +0x04 */
	void *allocCtx;					/* +0x08 */
	SceKernelLwMutexWork *mutex;			/* +0x0C */
	int httpReqId;					/* +0x10 */
	int ticketHandle;				/* +0x14 */
	int consoleTokenHandle;				/* +0x18 */
	SceUInt32 refCount;				/* +0x1C */
	SceUInt32 destroying;				/* +0x20 */
	SceUInt32 aborted;				/* +0x24 */
	NpOAuthRequest *next;				/* +0x28 */
};

extern NpOAuthContext *npOAuthGetContext(void);

extern int npOAuthReqCreate(NpOAuthRequest **outReq);
extern void npOAuthReqRelease(NpOAuthRequest *req);
extern int npOAuthReqAddRef(NpOAuthRequest *req, NpOAuthRequest **outReq);
extern int npOAuthReqAbort(NpOAuthRequest *req);
extern int npOAuthReqDestroy(NpOAuthRequest *req);
extern int npOAuthReqIsRunning(const NpOAuthRequest *req);
extern void npOAuthReqSetRunning(NpOAuthRequest *req);
extern int npOAuthReqSetHttpReqId(NpOAuthRequest *req, int httpReqId);
extern int npOAuthReqClearHttpReqId(NpOAuthRequest *req);
extern int npOAuthReqSetTicketHandle(NpOAuthRequest *req, int ticketHandle);
extern int npOAuthReqClearTicketHandle(NpOAuthRequest *req);
extern int npOAuthReqSetConsoleTokenHandle(NpOAuthRequest *req, int consoleTokenHandle);
extern int npOAuthReqClearConsoleTokenHandle(NpOAuthRequest *req);

/* OAuth request structs (matches Sony ABI in shell.self) */
struct NpOAuthAuthCodeRequest {
	char clientId[0x88];		/* +0x000 */
	char scope[0x401];		/* +0x088 */
};

struct NpOAuthAuthCodeWithRedirectRequest {
	char clientId[0x88];		/* +0x000 */
	char scope[0x401];		/* +0x088 */
	char redirectUri[0x400];	/* +0x489 */
};

struct NpOAuthConsoleToken {
	char token[0x1810];		/* +0x0000 */
};

struct NpOAuthAccessToken {
	SceUInt8 data[0x108];		/* +0x000 */
};

struct NpOAuthIdToken {
	SceUInt8 data[0x260];		/* +0x000 */
};

struct NpOAuthErrorInfo {
	SceUInt32 flags;		/* +0x000 */
	int hasError;			/* +0x004 */
	int statusCode;			/* +0x008 */
	int hasErrorCode;		/* +0x00C */
	int errorCode;			/* +0x010 */
	char padding[0x41];		/* +0x014 */
	char errorDesc[0x101];		/* +0x055 */
};

struct NpOAuthIdTokenClaims {
	SceUInt32 flags;		/* +0x000 */
	SceUInt8 header[0x154];		/* +0x004 */
	int *outEnvIssuerId;		/* +0x158 */
};

struct NpOAuthNpssoResponse {
	NpOAuthErrorInfo err;		/* +0x000 */
	char npssoToken[0x401];		/* +0x158 */
	SceUInt8 reserved[0x0F];	/* +0x559 */
	NpOAuthIdTokenClaims idToken;	/* +0x568 */
};

struct NpOAuthAuthorizeResponse {
	NpOAuthErrorInfo err;		/* +0x000 */
	char grantCode[0x88];		/* +0x158 */
};

struct NpOAuthAccessTokenResponse {
	NpOAuthErrorInfo err;		/* +0x000 */
	char accessToken[0x100];	/* +0x158 */
	SceRtcTick expireTick;		/* +0x258 */
};

#endif /* VSH_APP_SHELL_SRC_NP_OAUTH_INTERNAL_H */
