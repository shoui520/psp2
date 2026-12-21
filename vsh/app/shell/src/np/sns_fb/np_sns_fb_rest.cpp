/*
 * np_sns_fb_rest.cpp
 * Facebook REST API queries (permissions, proxy.authorize) and feed post wrapper
 * (3.650.011-CEX: 0x81339FBC..0x8133AF1D, 0x813FA5B6..0x813FA63F).
 */
#include "np_sns_fb_internal.h"
#include <rtc.h>

#define NP_SNS_FB_ERROR_INVALID_URL	(-2141875189)	/* 0x8055940B */

extern "C" {
void *sceNpCommonMallocNpServerName(SceSize size, SceSize align);
void sceNpCommonFreeNpServerName(void *ptr);
int sceHttpCreateConnectionWithURL(int tmplId, const char *url, int enableKeepalive);
int sceHttpCreateRequestWithURL(int connId, int method, const char *url, SceUInt64 contentLength);
int sceHttpSendRequest(int reqId, const void *postData, SceSize size);
int sceHttpGetStatusCode(int reqId, int *statusCode);
int sceHttpDeleteRequest(int reqId);
int sceHttpDeleteConnection(int connId);
int sceMd5BlockInit(void *ctx);
int sceMd5BlockUpdate(void *ctx, const void *data, SceSize len);
int sceMd5BlockResult(void *ctx, void *digest);
}

extern int g_snsFbHttpReqSubInit;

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

struct SnsFbPermNodeLayout {
	void *vtable;			/* +0x000 */
	char name[65];			/* +0x004 */
	char grantUrl[256];		/* +0x045 */
	char permValue[256];		/* +0x145 */
	unsigned char granted;		/* +0x245 */
	SnsFbPermNodeLayout *prev;	/* +0x248 */
	SnsFbPermNodeLayout *next;	/* +0x24C */
};

struct SnsFbPermListLayout {
	void *vtable;			/* +0x000 */
	SnsFbPermNodeLayout sentinel;	/* +0x004..+0x253 */
};

struct SnsFbRestErrorOut {
	int errorCode;			/* +0x00 */
	char *errorMsg;			/* +0x04 */
	int errorMsgSize;		/* +0x08 */
	int reserved;			/* +0x0C */
};

struct SnsFbFeedErrorOut {
	int errorCode;			/* +0x00 */
	char *errorMsg;			/* +0x04 */
	SceSize errorMsgSize;		/* +0x08 */
	unsigned char flag;		/* +0x0C */
};

extern int npSnsFbReqAcquire(int ctxId, SnsFbUtilReq **outReq);
extern void npSnsFbReqRelease(SnsFbUtilReq *req);
extern int npSnsFbReqSetHttpConnAndReqId(int ctxId, int connId, int reqId);
extern int npSnsFbReqClearHttpConnAndReqId(int ctxId);
extern int npSnsFbReqCheckState(int ctxId);
extern int npSnsFbReqFilterResult(int err, int ctxId);
extern int npSnsFbMapHttpError(int statusCode);
extern int npSnsFbMapSysError(int err);

extern int npSnsFbParsePermInfoResponse(int connId, int reqId, void *list,
					SnsFbRestErrorOut *errOut);
extern int npSnsFbParsePermResponse(int connId, int reqId, void *list,
				    SnsFbRestErrorOut *errOut);
extern int npSnsFbParseProxyAuthResponse(int connId, int reqId, void *outToken,
					 SceUInt64 *outExpiry, SnsFbRestErrorOut *errOut);
extern int npSnsFbFeedPostExecute(void *client, const void *cfg, const char *sessionKey,
				  int reserved, const char *message, const char *attachment,
				  const char *actionLinks, int optA, int optB,
				  SnsFbFeedErrorOut *errOut);

static const char kFbRestAppKey[] = "5a50948ea6da096edbba782aad6cbbb4";

/* Locale table (0x81546850, 20 entries + NULL terminator) */
static const char *const kFbLocaleTable[] = {
	"ja_JP", "en_US", "fr_FR", "es_ES", "de_DE",
	"it_IT", "nl_NL", "pt_PT", "ru_RU", "ko_KR",
	"zh_HK", "zh_CN", "fi_FI", "sv_SE", "da_DK",
	"nb_NO", "pl_PL", "pt_BR", "en_GB", "tr_TR",
	NULL
};

static int computeMd5Hex(const char *params, const char *secret, char *outHex, SceSize outSize)
{
	unsigned char md5Ctx[112];
	unsigned char digest[16];

	int ret = sceMd5BlockInit(md5Ctx);
	if (ret != 0) {
		return ret;
	}
	sceMd5BlockUpdate(md5Ctx, params, sceClibStrnlen(params, 0x7FFFFFFFu));
	sceMd5BlockUpdate(md5Ctx, secret, sceClibStrnlen(secret, 0x7FFFFFFFu));
	sceMd5BlockResult(md5Ctx, digest);
	char *dst = outHex;
	for (int i = 0; i < 16; i++) {
		sceClibSnprintf(dst, outSize, "%02x", digest[i]);
		dst += 2;
	}
	outHex[32] = '\0';
	return 0;
}

int npSnsFbQueryPermissionsRest(int ctxId, const char *sessionKey, const char *sessionSecret,
				int localeIdx, void *listPtr, char *errBuf,
				SceSize errSize, int *outErrorCode)
{
	SnsFbPermListLayout *list = static_cast<SnsFbPermListLayout *>(listPtr);
	char signBuf[801];
	char sigHex[33];
	char fqlRaw[641];
	char fqlEnc[641];
	SnsFbUtilReq *req = NULL;
	int statusCode = 0;
	int connId = 0;
	int reqId = 0;
	int ret;

	sceClibMemset(signBuf, 0, sizeof(signBuf));
	sceClibMemset(sigHex, 0, sizeof(sigHex));
	sceClibMemset(fqlRaw, 0, sizeof(fqlRaw));
	sceClibMemset(fqlEnc, 0, sizeof(fqlEnc));

	int numLocales = 0;
	while (kFbLocaleTable[numLocales] != NULL) {
		numLocales++;
	}
	if (localeIdx < 0 || localeIdx >= numLocales) {
		localeIdx = 1;
	}
	const char *locale = kFbLocaleTable[localeIdx];

	if (g_snsFbHttpReqSubInit == 0) {
		ret = NP_SNS_FB_ERROR_NOT_INITIALIZED;
	} else if (ctxId == 0 || sessionKey == NULL || sessionSecret == NULL || locale == NULL) {
		ret = NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	} else {
		ret = npSnsFbReqAcquire(ctxId, &req);
		if (ret >= 0) {
			if (req->reqStateC != 0) {
				return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
			}
			req->reqStateC = 1;
			sceClibStrncat(fqlRaw, "query=SELECT ", 0x280u);
			sceClibStrncat(fqlEnc, "query=SELECT+", 0x280u);
			sceClibStrncat(fqlRaw, "permission_name,header,summary", 0x273u);
			sceClibStrncat(fqlEnc, "permission_name%2Cheader%2Csummary", 0x273u);
			sceClibStrncat(fqlRaw, " FROM permissions_info WHERE permission_name IN (", 0x255u);
			sceClibStrncat(fqlEnc, "+FROM+permissions_info+WHERE+permission_name+IN+%28", 0x251u);
			SceSize remRaw = 548;
			SceSize remEnc = 542;
			int first = 1;
			for (SnsFbPermNodeLayout *cur = list->sentinel.next; cur != NULL; cur = cur->next) {
				if (cur->granted == 0) {
					if (!first) {
						sceClibStrncat(fqlRaw, ",", remRaw);
						remRaw--;
						sceClibStrncat(fqlEnc, "%2C", remEnc);
						remEnc -= 3;
					}
					sceClibStrncat(fqlRaw, "\"", remRaw);
					sceClibStrncat(fqlEnc, "%22", remEnc);
					sceClibStrncat(fqlRaw, cur->name, remRaw - 1);
					remRaw -= sceClibStrnlen(cur->name, 0x7FFFFFFFu) + 1;
					sceClibStrncat(fqlEnc, cur->name, remEnc - 1);
					remEnc -= sceClibStrnlen(cur->name, 0x7FFFFFFFu) + 1;
					sceClibStrncat(fqlRaw, "\"", remRaw);
					remRaw--;
					sceClibStrncat(fqlEnc, "%22", remEnc);
					remEnc -= 3;
					first = 0;
				}
			}
			sceClibStrncat(fqlRaw, ")", remRaw);
			sceClibStrncat(fqlEnc, "%29", remEnc);

			sceClibStrncat(signBuf, "api_key=", 0x320u);
			sceClibStrncat(signBuf, kFbRestAppKey, 0x318u);
			SceSize rem = 792 - sceClibStrnlen(kFbRestAppKey, 0x7FFFFFFFu);
			sceClibStrncat(signBuf, "locale=", rem);
			sceClibStrncat(signBuf, locale, rem - 7);
			rem -= sceClibStrnlen(locale, 0x7FFFFFFFu) + 7;
			sceClibStrncat(signBuf, "method=facebook.fql.query", rem);
			rem -= 25;
			sceClibStrncat(signBuf, fqlRaw, rem);
			rem -= sceClibStrnlen(fqlRaw, 0x7FFFFFFFu);
			sceClibStrncat(signBuf, "session_key=", rem);
			sceClibStrncat(signBuf, sessionKey, rem - 12);
			rem -= sceClibStrnlen(sessionKey, 0x7FFFFFFFu) + 12;
			sceClibStrncat(signBuf, "v=1.0", rem);

			ret = computeMd5Hex(signBuf, sessionSecret, sigHex, sizeof(sigHex));
			if (ret == 0) {
				sceClibMemset(signBuf, 0, sizeof(signBuf));
				sceClibStrncat(signBuf, "https://api.facebook.com/restserver.php", 0x320u);
				sceClibStrncat(signBuf, "?", 0x2F9u);
				sceClibStrncat(signBuf, "api_key=", 0x2F8u);
				sceClibStrncat(signBuf, kFbRestAppKey, 0x2F0u);
				rem = 752 - sceClibStrnlen(kFbRestAppKey, 0x7FFFFFFFu);
				sceClibStrncat(signBuf, "&", rem);
				sceClibStrncat(signBuf, "locale=", rem - 1);
				sceClibStrncat(signBuf, locale, rem - 8);
				rem -= sceClibStrnlen(locale, 0x7FFFFFFFu) + 8;
				sceClibStrncat(signBuf, "&", rem);
				sceClibStrncat(signBuf, "method=facebook.fql.query", rem - 1);
				sceClibStrncat(signBuf, "&", rem - 26);
				sceClibStrncat(signBuf, fqlEnc, rem - 27);
				rem -= sceClibStrnlen(fqlEnc, 0x7FFFFFFFu) + 27;
				sceClibStrncat(signBuf, "&", rem);
				sceClibStrncat(signBuf, "session_key=", rem - 1);
				sceClibStrncat(signBuf, sessionKey, rem - 13);
				rem -= sceClibStrnlen(sessionKey, 0x7FFFFFFFu) + 13;
				sceClibStrncat(signBuf, "&", rem);
				sceClibStrncat(signBuf, "v=1.0", rem - 1);
				sceClibStrncat(signBuf, "&", rem - 6);
				sceClibStrncat(signBuf, "sig=", rem - 7);
				sceClibStrncat(signBuf, sigHex, rem - 11);

				connId = sceHttpCreateConnectionWithURL(g_snsFbHttpReqSubInit, signBuf, 0);
				if (connId > 0) {
					reqId = sceHttpCreateRequestWithURL(connId, 0, signBuf, 0);
					if (reqId > 0) {
						ret = npSnsFbReqSetHttpConnAndReqId(ctxId, connId, reqId);
						if (ret >= 0) {
							ret = npSnsFbReqCheckState(ctxId);
							if (ret >= 0) {
								ret = sceHttpSendRequest(reqId, NULL, 0);
								if (ret >= 0) {
									ret = sceHttpGetStatusCode(reqId, &statusCode);
									if (ret >= 0 && statusCode == 200) {
										char msgBuf[64];
										SnsFbRestErrorOut errOut;
										sceClibMemset(msgBuf, 0, sizeof(msgBuf));
										sceClibMemset(&errOut, 0, sizeof(errOut));
										errOut.errorMsg = msgBuf;
										errOut.errorMsgSize = sizeof(msgBuf);
										ret = npSnsFbMapSysError(
											npSnsFbParsePermInfoResponse(
												connId, reqId, list, &errOut));
										if (ret < 0 && errOut.errorCode != 0) {
											if (outErrorCode != NULL) {
												*outErrorCode = errOut.errorCode;
											}
											sceClibStrncpy(errBuf, msgBuf, errSize);
											ret = npSnsFbMapHttpError(errOut.errorCode);
										}
									}
								}
							}
						}
					} else {
						ret = reqId;
						reqId = 0;
					}
				} else {
					ret = connId;
					connId = 0;
				}
			}
		}
	}
	npSnsFbReqClearHttpConnAndReqId(ctxId);
	if (req != NULL) {
		npSnsFbReqRelease(req);
		req = NULL;
	}
	if (reqId > 0) {
		sceHttpDeleteRequest(reqId);
	}
	if (connId > 0) {
		sceHttpDeleteConnection(connId);
	}
	return npSnsFbReqFilterResult(ret, ctxId);
}

int npSnsFbQueryPermissionsFql(int ctxId, const char *accessToken, const char *uid,
			       void *listPtr, char *errBuf, SceSize errSize, int *outErrorCode)
{
	SnsFbPermListLayout *list = static_cast<SnsFbPermListLayout *>(listPtr);
	SnsFbUtilReq *req = NULL;
	int statusCode = 0;
	int connId = 0;
	int reqId = 0;
	int ret;

	char *url = static_cast<char *>(sceNpCommonMallocNpServerName(4643, errSize));
	if (url == NULL) {
		ret = NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	} else {
		sceClibMemset(url, 0, 0x1223u);
		if (g_snsFbHttpReqSubInit == 0) {
			ret = NP_SNS_FB_ERROR_NOT_INITIALIZED;
		} else if (ctxId == 0 || accessToken == NULL || uid == NULL) {
			ret = NP_SNS_FB_ERROR_INVALID_ARGUMENT;
		} else {
			ret = npSnsFbReqAcquire(ctxId, &req);
			if (ret >= 0) {
				if (req->reqStateC != 0) {
					return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
				}
				req->reqStateC = 1;
				sceClibStrncat(url, "https://api.facebook.com/method/fql.query", 0x1222u);
				sceClibStrncat(url, "?access_token=", 0x11F9u);
				sceClibStrncat(url, accessToken, 0x11EBu);
				SceSize rem = 4587 - sceClibStrnlen(accessToken, 0x7FFFFFFFu);
				sceClibStrncat(url, "&", rem);
				sceClibStrncat(url, "query=SELECT+", rem - 1);
				rem -= 14;
				int first = 1;
				for (SnsFbPermNodeLayout *cur = list->sentinel.next; cur != NULL; cur = cur->next) {
					if (cur->granted == 0) {
						if (!first) {
							sceClibStrncat(url, "%2C", rem);
							rem -= 3;
						}
						sceClibStrncat(url, cur->name, rem);
						rem -= sceClibStrnlen(cur->name, 0x7FFFFFFFu);
						first = 0;
					}
				}
				sceClibStrncat(url, "+FROM+permissions+WHERE+uid+%3D+", rem);
				sceClibStrncat(url, uid, rem - 32);

				connId = sceHttpCreateConnectionWithURL(g_snsFbHttpReqSubInit, url, 0);
				if (connId > 0) {
					reqId = sceHttpCreateRequestWithURL(connId, 0, url, 0);
					if (reqId > 0) {
						ret = npSnsFbReqSetHttpConnAndReqId(ctxId, connId, reqId);
						if (ret >= 0) {
							ret = npSnsFbReqCheckState(ctxId);
							if (ret >= 0) {
								ret = sceHttpSendRequest(reqId, NULL, 0);
								if (ret >= 0) {
									ret = sceHttpGetStatusCode(reqId, &statusCode);
									if (ret >= 0 && statusCode == 200) {
										char msgBuf[64];
										SnsFbRestErrorOut errOut;
										sceClibMemset(msgBuf, 0, sizeof(msgBuf));
										sceClibMemset(&errOut, 0, sizeof(errOut));
										errOut.errorMsg = msgBuf;
										errOut.errorMsgSize = sizeof(msgBuf);
										ret = npSnsFbMapSysError(
											npSnsFbParsePermResponse(
												connId, reqId, list, &errOut));
										if (ret < 0 && errOut.errorCode != 0) {
											if (outErrorCode != NULL) {
												*outErrorCode = errOut.errorCode;
											}
											sceClibStrncpy(errBuf, msgBuf, errSize);
											ret = npSnsFbMapHttpError(errOut.errorCode);
										}
									}
								}
							}
						}
					} else {
						ret = reqId;
						reqId = 0;
					}
				} else {
					ret = connId;
					connId = 0;
				}
			}
		}
	}
	if (url != NULL) {
		sceNpCommonFreeNpServerName(url);
	}
	npSnsFbReqClearHttpConnAndReqId(ctxId);
	if (req != NULL) {
		npSnsFbReqRelease(req);
		req = NULL;
	}
	if (reqId > 0) {
		sceHttpDeleteRequest(reqId);
	}
	if (connId > 0) {
		sceHttpDeleteConnection(connId);
	}
	return npSnsFbReqFilterResult(ret, ctxId);
}

int npSnsFbProxyAuthorize(int ctxId, const char *sessionKey, const char *sessionSecret,
			  const char *proxiedAppId, const char *remoteAppId,
			  const char *permissions, void *outToken, SceUInt64 *outExpiry,
			  char *errBuf, SceSize errSize, int *outErrorCode)
{
	char sigHex[33];
	SnsFbUtilReq *req = NULL;
	SceUInt64 expiry = 0;
	SceRtcTick tick;
	SceDateTime time;
	SceUInt64 pullTime = 0;
	int statusCode = 0;
	int connId = 0;
	int reqId = 0;
	int ret;

	tick.tick = 0;
	char *url = static_cast<char *>(sceNpCommonMallocNpServerName(4643, errSize));
	if (url == NULL) {
		ret = NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	} else {
		sceClibMemset(url, 0, 0x1223u);
		sceClibMemset(sigHex, 0, sizeof(sigHex));
		if (g_snsFbHttpReqSubInit == 0) {
			ret = NP_SNS_FB_ERROR_NOT_INITIALIZED;
		} else if (ctxId == 0 || sessionKey == NULL || sessionSecret == NULL ||
			   proxiedAppId == NULL || remoteAppId == NULL || outExpiry == NULL) {
			ret = NP_SNS_FB_ERROR_INVALID_ARGUMENT;
		} else {
			ret = npSnsFbReqAcquire(ctxId, &req);
			if (ret >= 0) {
				if (req->reqStateC != 0) {
					return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
				}
				req->reqStateC = 1;
				sceClibStrncat(url, "api_key=", 0x1222u);
				sceClibStrncat(url, kFbRestAppKey, 0x121Au);
				SceSize rem = 4634 - sceClibStrnlen(kFbRestAppKey, 0x7FFFFFFFu);
				sceClibStrncat(url, "method=facebook.proxy.authorize", rem);
				rem -= 31;
				if (permissions != NULL && permissions[0] != '\0') {
					sceClibStrncat(url, "permissions=", rem);
					sceClibStrncat(url, permissions, rem - 12);
					rem -= sceClibStrnlen(permissions, 0x7FFFFFFFu) + 12;
				}
				sceClibStrncat(url, "proxied_app_id=", rem);
				sceClibStrncat(url, proxiedAppId, rem - 15);
				rem -= sceClibStrnlen(proxiedAppId, 0x7FFFFFFFu) + 15;
				sceClibStrncat(url, "remote_app_id=", rem);
				sceClibStrncat(url, remoteAppId, rem - 14);
				rem -= sceClibStrnlen(remoteAppId, 0x7FFFFFFFu) + 14;
				sceClibStrncat(url, "session_key=", rem);
				sceClibStrncat(url, sessionKey, rem - 12);
				rem -= sceClibStrnlen(sessionKey, 0x7FFFFFFFu) + 12;
				sceClibStrncat(url, "v=1.0", rem);

				ret = computeMd5Hex(url, sessionSecret, sigHex, sizeof(sigHex));
				if (ret == 0) {
					sceClibMemset(url, 0, 0x1223u);
					sceClibStrncat(url, "https://api.facebook.com/restserver.php", 0x1222u);
					sceClibStrncat(url, "?", 0x11FBu);
					sceClibStrncat(url, "api_key=", 0x11FAu);
					sceClibStrncat(url, kFbRestAppKey, 0x11F2u);
					rem = 4594 - sceClibStrnlen(kFbRestAppKey, 0x7FFFFFFFu);
					sceClibStrncat(url, "&", rem);
					sceClibStrncat(url, "method=facebook.proxy.authorize", rem - 1);
					rem -= 32;
					if (permissions != NULL && permissions[0] != '\0') {
						sceClibStrncat(url, "&", rem);
						sceClibStrncat(url, "permissions=", rem - 1);
						sceClibStrncat(url, permissions, rem - 13);
						rem -= sceClibStrnlen(permissions, 0x7FFFFFFFu) + 13;
					}
					sceClibStrncat(url, "&", rem);
					sceClibStrncat(url, "proxied_app_id=", rem - 1);
					sceClibStrncat(url, proxiedAppId, rem - 16);
					rem -= sceClibStrnlen(proxiedAppId, 0x7FFFFFFFu) + 16;
					sceClibStrncat(url, "&", rem);
					sceClibStrncat(url, "remote_app_id=", rem - 1);
					sceClibStrncat(url, remoteAppId, rem - 15);
					rem -= sceClibStrnlen(remoteAppId, 0x7FFFFFFFu) + 15;
					sceClibStrncat(url, "&", rem);
					sceClibStrncat(url, "session_key=", rem - 1);
					sceClibStrncat(url, sessionKey, rem - 13);
					rem -= sceClibStrnlen(sessionKey, 0x7FFFFFFFu) + 13;
					sceClibStrncat(url, "&", rem);
					sceClibStrncat(url, "v=1.0", rem - 1);
					sceClibStrncat(url, "&", rem - 6);
					sceClibStrncat(url, "sig=", rem - 7);
					sceClibStrncat(url, sigHex, rem - 11);

					connId = sceHttpCreateConnectionWithURL(g_snsFbHttpReqSubInit, url, 0);
					if (connId > 0) {
						reqId = sceHttpCreateRequestWithURL(connId, 0, url, 0);
						if (reqId > 0) {
							ret = npSnsFbReqSetHttpConnAndReqId(ctxId, connId, reqId);
							if (ret >= 0) {
								ret = npSnsFbReqCheckState(ctxId);
								if (ret >= 0) {
									ret = sceHttpSendRequest(reqId, NULL, 0);
									if (ret >= 0) {
										ret = sceHttpGetStatusCode(reqId, &statusCode);
										if (ret >= 0 && statusCode == 200) {
											char msgBuf[64];
											SnsFbRestErrorOut errOut;
											sceClibMemset(msgBuf, 0, sizeof(msgBuf));
											sceClibMemset(&errOut, 0, sizeof(errOut));
											errOut.errorMsg = msgBuf;
											errOut.errorMsgSize = sizeof(msgBuf);
											ret = npSnsFbMapSysError(
												npSnsFbParseProxyAuthResponse(
													connId, reqId, outToken,
													&expiry, &errOut));
											if (ret >= 0) {
												ret = sceRtcGetCurrentNetworkTick(&tick);
												if (ret >= 0) {
													ret = sceRtcSetTick(&time, &tick);
													if (ret >= 0) {
														ret = sceRtcGetTime64_t(&time, &pullTime);
														if (ret >= 0) {
															*outExpiry = expiry - pullTime;
														}
													}
												}
											} else if (errOut.errorCode != 0) {
												if (outErrorCode != NULL) {
													*outErrorCode = errOut.errorCode;
												}
												sceClibStrncpy(errBuf, msgBuf, errSize);
												ret = npSnsFbMapHttpError(errOut.errorCode);
											}
										}
									}
								}
							}
						} else {
							ret = reqId;
							reqId = 0;
						}
					} else {
						ret = connId;
						connId = 0;
					}
				}
			}
		}
	}
	if (url != NULL) {
		sceNpCommonFreeNpServerName(url);
	}
	npSnsFbReqClearHttpConnAndReqId(ctxId);
	if (req != NULL) {
		npSnsFbReqRelease(req);
		req = NULL;
	}
	if (reqId > 0) {
		sceHttpDeleteRequest(reqId);
	}
	if (connId > 0) {
		sceHttpDeleteConnection(connId);
	}
	return npSnsFbReqFilterResult(ret, ctxId);
}

int npSnsFbFeedClientPost(void *client, const void *cfg, const char *sessionKey,
			  const char *message, const char *attachment, const char *actionLinks,
			  int optA, int optB, int *outHttpStatus)
{
	SnsFbFeedErrorOut errOut;

	sceClibMemset(&errOut, 0, sizeof(errOut));
	if (outHttpStatus != NULL) {
		*outHttpStatus = 0;
	}
	int ret = npSnsFbFeedPostExecute(client, cfg, sessionKey, 0, message, attachment,
					 actionLinks, optA, optB, &errOut);
	if (ret == NP_SNS_FB_ERROR_INVALID_URL && outHttpStatus != NULL) {
		*outHttpStatus = errOut.errorCode;
	}
	return ret;
}
