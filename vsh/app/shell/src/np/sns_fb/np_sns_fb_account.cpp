/*
 * np_sns_fb_account.cpp
 * Account link/session/settings check helpers for SceNpSnsFb
 * (3.650.011-CEX: 0x81338C54..0x81338DA5, 0x81339D6A..0x81339F7F,
 *  0x8133C1F8..0x8133C2FB, 0x8133C470..0x8133C6FB).
 */
#include "np_sns_fb_internal.h"

#define NP_SNS_FB_ERROR_NOT_SIGNED_IN	(-2141875188)	/* 0x8055940C */
#define NP_SNS_FB_ERROR_NO_ACCOUNT	(-2141875185)	/* 0x8055940F */
#define NP_SNS_FB_ERROR_DISABLED	(-2141875184)	/* 0x80559410 */
#define NP_SNS_FB_ERROR_RESTRICTED	(-2141875182)	/* 0x80559412 */
#define NP_SNS_FB_ERROR_NO_AUTH		(-2141911798)	/* 0x8055050A */
#define NP_SNS_FB_ERROR_EXPIRED_AUTH	(-2141911797)	/* 0x8055050B */

struct SnsFbUtilReq {
	int refCount;			/* +0x00 */
	int destroyed;			/* +0x04 */
	int reqStateA;			/* +0x08 */
	int reqStateB;			/* +0x0C */
	int reqStateC;			/* +0x10 */
	int ctxId;			/* +0x14 */
	int accountReqId;		/* +0x18 */
	int httpReqId;			/* +0x1C */
	int httpConnId;			/* +0x20 */
	int jsonParserHandle;		/* +0x24 */
	int extraState;			/* +0x28 */
	sce::Np::SnsFb::SnsFbMutex *mutex; /* +0x2C */
	SnsFbUtilReq *next;		/* +0x30 */
	SnsFbUtilReq *prev;		/* +0x34 */
};

struct SnsFbHttpClientConfig {
	int tmplId;			/* +0x00 */
	const char *appKey;		/* +0x04 */
	const char *appSecret;		/* +0x08 */
	sce::Np::SnsFb::AllocFn alloc;	/* +0x0C */
	sce::Np::SnsFb::FreeFn free;	/* +0x10 */
	SceUInt32 flags;		/* +0x14 */
};

struct SnsFbSessionData {
	char sessionKey[151];		/* +0x000 */
	char sessionSecret[33];		/* +0x097 */
	char uid[277];			/* +0x0B8 */
};					/* sizeof == 0x1CD */

extern SceUInt8 g_snsFbInitialized;
extern int g_snsFbJsonSubTmplId;

extern int npSnsFbRegGetAccount(char *account);
extern int npSnsFbRegSetAccount(const char *account);
extern int npSnsFbRegGetSession(char *sessionKey, char *sessionSecret, char *uid);
extern int npSnsFbRegSetSession(const char *sessionKey, const char *sessionSecret, const char *uid);
extern int npSnsFbRegGetShareSettings(int *shareTrophy, int *sharePurchase,
				      int *shareRating, int *gameIntegrations);

extern int npSnsFbReqAcquire(int ctxId, SnsFbUtilReq **outReq);
extern void npSnsFbReqRelease(SnsFbUtilReq *req);
extern int npSnsFbReqSetHttpReqId(int ctxId, int reqId);
extern int npSnsFbReqClearHttpReqId(int ctxId);
extern int npSnsFbReqSetHttpConnId(int ctxId, int connId);
extern int npSnsFbReqClearHttpConnId(int ctxId);
extern int npSnsFbReqCheckState(int ctxId);
extern int npSnsFbReqFilterResult(int err, int ctxId);
extern int npSnsFbMapHttpError(int statusCode);
extern int npSnsFbMapSysError(int err);

extern int npAccountIsSignedIn(void);
extern int npAccountCreateRequest(void);
extern int npAccountDestroyRequest(int reqId);
extern int npAccountGetProfileAndMeta(int reqId, void *profile, void *meta);

extern "C" {
int npSnsFbJsonClientCreate(const void *cfg, void **outClient);
int npSnsFbJsonClientDestroy(const void *cfg, void *client);
}
extern int npSnsFbJsonClientLogin(const SnsFbHttpClientConfig *cfg, SnsFbSessionData *outSession,
				  void *client, const char *account, const char *password,
				  int *outHttpStatus);
extern int npSnsFbJsonClientVerify(const SnsFbHttpClientConfig *cfg, const char *sessionKey,
				   void *client, char *outUid, int *outHttpStatus);

static const char kFbAppKey[] = "5a50948ea6da096edbba782aad6cbbb4";
static const char kFbAppSecret[] = "5d0c42e44385e46c8ef90354f07baf0f";

static int getShareSettingFlag(int *outFlag, int which)
{
	char account[320];

	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (outFlag == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	sceClibMemset(account, 0, sizeof(account));
	if (npSnsFbRegGetAccount(account) >= 0 && account[0] != '\0') {
		int value = 0;
		int *pTrophy = (which == 0) ? &value : NULL;
		int *pPurchase = (which == 1) ? &value : NULL;
		int *pRating = (which == 2) ? &value : NULL;
		int ret = npSnsFbRegGetShareSettings(pTrophy, pPurchase, pRating, NULL);
		if (ret < 0) {
			*outFlag = 0;
			return ret;
		}
		*outFlag = (value != 0) ? 1 : 0;
		return 0;
	}
	*outFlag = 0;
	return 0;
}

int npSnsFbGetShareTrophy(int *outFlag)
{
	return getShareSettingFlag(outFlag, 0);
}

int npSnsFbGetSharePurchase(int *outFlag)
{
	return getShareSettingFlag(outFlag, 1);
}

int npSnsFbGetShareRating(int *outFlag)
{
	return getShareSettingFlag(outFlag, 2);
}

int npSnsFbIsAccountLinked(void)
{
	char account[320];

	if (g_snsFbInitialized == 0) {
		return 0;
	}
	sceClibMemset(account, 0, sizeof(account));
	if (npSnsFbRegGetAccount(account) < 0 || account[0] == '\0') {
		return 0;
	}
	return 1;
}

static __attribute__((noinline)) int fetchAccountProfile(int ctxId, int *outAllowed)
{
	SnsFbUtilReq *req = NULL;
	int acctCtx = 0;
	int ret;

	if (ctxId == 0 || outAllowed == NULL) {
		ret = NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	} else {
		ret = npSnsFbReqAcquire(ctxId, &req);
		if (ret >= 0) {
			if (req->reqStateC != 0) {
				return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
			}
			req->reqStateC = 1;
			acctCtx = npAccountCreateRequest();
			if (acctCtx >= 0) {
				ret = npSnsFbReqSetHttpReqId(ctxId, acctCtx);
				if (ret >= 0) {
					ret = npSnsFbReqCheckState(ctxId);
					if (ret >= 0) {
						SceUInt8 profile[0x1D0];
						SceUInt8 meta[0x10];
						sceClibMemset(profile, 0, sizeof(profile));
						sceClibMemset(meta, 0, sizeof(meta));
						ret = npAccountGetProfileAndMeta(acctCtx, profile, meta);
						if (ret >= 0) {
							*outAllowed = ((meta[14] & 0x80) == 0) ? 1 : 0;
						}
					}
				}
			} else {
				ret = acctCtx;
				acctCtx = 0;
			}
		}
	}
	npSnsFbReqClearHttpReqId(ctxId);
	if (acctCtx > 0) {
		npAccountDestroyRequest(acctCtx);
	}
	if (req != NULL) {
		npSnsFbReqRelease(req);
		req = NULL;
	}
	return npSnsFbReqFilterResult(ret, ctxId);
}

int npSnsFbCheckAccountLink(int ctxId, int *outLinked, int *outAllowed)
{
	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (outLinked == NULL || outAllowed == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	*outLinked = 0;
	*outAllowed = 0;
	int signedIn = npAccountIsSignedIn();
	int ret = (signedIn == 1) ? 0 : ((signedIn == 0) ? NP_SNS_FB_ERROR_NOT_SIGNED_IN : signedIn);
	if (ret < 0) {
		*outLinked = 0;
		return ret;
	}
	*outLinked = 1;
	ret = fetchAccountProfile(ctxId, outAllowed);
	if (ret < 0 && (ret == NP_SNS_FB_ERROR_NO_AUTH || ret == NP_SNS_FB_ERROR_EXPIRED_AUTH)) {
		*outLinked = 0;
	}
	return ret;
}

static void initClientConfig(SnsFbHttpClientConfig *cfg)
{
	sceClibMemset(cfg, 0, sizeof(*cfg));
	cfg->tmplId = g_snsFbJsonSubTmplId;
	cfg->appKey = kFbAppKey;
	cfg->appSecret = kFbAppSecret;
	cfg->alloc = sce::Np::SnsFb::snsFbMalloc;
	cfg->free = sce::Np::SnsFb::snsFbFree;
	cfg->flags = 0x2000;
}

static __attribute__((noinline)) int loginFacebook(int ctxId, const char *account, const char *password,
			 SnsFbSessionData *outSession, int *outHttpStatus)
{
	SnsFbHttpClientConfig cfg;
	SnsFbUtilReq *req = NULL;
	void *client = NULL;
	int httpStatus = 0;
	int ret;

	initClientConfig(&cfg);
	if (cfg.tmplId == 0) {
		ret = NP_SNS_FB_ERROR_NOT_INITIALIZED;
	} else if (ctxId == 0 || outSession == NULL) {
		ret = NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	} else {
		ret = npSnsFbReqAcquire(ctxId, &req);
		if (ret >= 0) {
			if (req->reqStateC != 0) {
				return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
			}
			req->reqStateC = 1;
			ret = npSnsFbMapSysError(npSnsFbJsonClientCreate(&cfg, &client));
			if (ret >= 0) {
				ret = npSnsFbReqSetHttpConnId(ctxId, reinterpret_cast<int>(client));
				if (ret >= 0) {
					ret = npSnsFbReqCheckState(ctxId);
					if (ret >= 0) {
						int raw = npSnsFbJsonClientLogin(
							&cfg, outSession, client, account, password,
							&httpStatus);
						if (outHttpStatus != NULL) {
							*outHttpStatus = httpStatus;
						}
						ret = npSnsFbMapSysError(raw);
						if (ret == -1) {
							ret = npSnsFbMapHttpError(httpStatus);
						}
					}
				}
			}
		}
	}
	npSnsFbReqClearHttpConnId(ctxId);
	if (req != NULL) {
		npSnsFbReqRelease(req);
		req = NULL;
	}
	if (client != NULL) {
		npSnsFbMapSysError(npSnsFbJsonClientDestroy(&cfg, client));
	}
	return npSnsFbReqFilterResult(ret, ctxId);
}

static __attribute__((noinline)) int verifyFacebook(int ctxId, const char *sessionKey)
{
	SnsFbHttpClientConfig cfg;
	SnsFbUtilReq *req = NULL;
	void *client = NULL;
	int httpStatus = 0;
	int ret;

	initClientConfig(&cfg);
	if (cfg.tmplId == 0) {
		ret = NP_SNS_FB_ERROR_NOT_INITIALIZED;
	} else if (ctxId == 0 || sessionKey == NULL) {
		ret = NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	} else {
		ret = npSnsFbReqAcquire(ctxId, &req);
		if (ret >= 0) {
			if (req->reqStateC != 0) {
				return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
			}
			req->reqStateC = 1;
			ret = npSnsFbMapSysError(npSnsFbJsonClientCreate(&cfg, &client));
			if (ret >= 0) {
				ret = npSnsFbReqSetHttpConnId(ctxId, reinterpret_cast<int>(client));
				if (ret >= 0) {
					ret = npSnsFbReqCheckState(ctxId);
					if (ret >= 0) {
						char uidBuf[24];
						sceClibMemset(uidBuf, 0, 21);
						int raw = npSnsFbJsonClientVerify(
							&cfg, sessionKey, client, uidBuf,
							&httpStatus);
						ret = npSnsFbMapSysError(raw);
						if (ret >= 0) {
							uidBuf[20] = '\0';
						} else if (ret == -1) {
							ret = npSnsFbMapHttpError(httpStatus);
						}
					}
				}
			}
		}
	}
	npSnsFbReqClearHttpConnId(ctxId);
	if (req != NULL) {
		npSnsFbReqRelease(req);
		req = NULL;
	}
	if (client != NULL) {
		npSnsFbMapSysError(npSnsFbJsonClientDestroy(&cfg, client));
	}
	return npSnsFbReqFilterResult(ret, ctxId);
}

int npSnsFbUpdateSession(int ctxId, const char *account, const char *password,
			 int *outHttpStatus)
{
	SnsFbSessionData session;

	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (account == NULL || password == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	sceClibMemset(&session, 0, sizeof(session));
	if (account[0] == '\0') {
		int ret = npSnsFbRegGetSession(session.sessionKey, session.sessionSecret, session.uid);
		if (ret < 0) {
			return ret;
		}
		if (session.sessionKey[0] == '\0') {
			return NP_SNS_FB_ERROR_NO_ACCOUNT;
		}
		return verifyFacebook(ctxId, session.sessionKey);
	}
	int ret = loginFacebook(ctxId, account, password, &session, outHttpStatus);
	if (ret < 0) {
		return ret;
	}
	ret = npSnsFbRegSetAccount(account);
	if (ret < 0) {
		return ret;
	}
	ret = npSnsFbRegSetSession(session.sessionKey, session.sessionSecret, session.uid);
	if (ret < 0) {
		return ret;
	}
	return 0;
}
