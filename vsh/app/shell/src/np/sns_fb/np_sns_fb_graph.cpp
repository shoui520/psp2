/*
 * np_sns_fb_graph.cpp
 * Facebook Graph/REST operations (feed, trophy/purchase/rating posts, permissions)
 * (3.650.011-CEX: 0x81338DA6..0x81339BF9, 0x8133C812..0x8133C963, 0x8133C994..0x8133CC13).
 */
#include "np_sns_fb_internal.h"
#include "src/livespace_db/lsdb_keys.h"
#include "../../../plugins.h"
#include <common/char_encoding.h>
#include <std/string.h>
#include <string.h>

#define NP_SNS_FB_ERROR_NOT_SIGNED_IN	(-2141875188)	/* 0x8055940C */
#define NP_SNS_FB_ERROR_DENIED		(-2141875186)	/* 0x8055940E */
#define NP_SNS_FB_ERROR_NO_ACCOUNT	(-2141875185)	/* 0x8055940F */
#define NP_SNS_FB_ERROR_DISABLED	(-2141875184)	/* 0x80559410 */
#define NP_SNS_FB_ERROR_RESTRICTED	(-2141875182)	/* 0x80559412 */

extern SceUInt8 g_snsFbInitialized;
extern int g_snsFbHttpSubTmplId;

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

struct SnsFbSessionData {
	char sessionKey[151];		/* +0x000 */
	char sessionSecret[33];		/* +0x097 */
	char uid[277];			/* +0x0B8 */
};

struct SnsFbFeedConfig {
	const char *appKey;		/* +0x00 */
	const char *appSecret;		/* +0x04 */
	SceUInt32 flags;		/* +0x08 */
	int tmplId;			/* +0x0C */
};

struct SnsFbPermOutEntry {
	char grantUrl[0x100];		/* +0x000 */
	char permName[0x100];		/* +0x100 */
	unsigned char granted;		/* +0x200 */
};					/* sizeof == 0x201 */

struct SnsFbPermQueryOut {
	int count;			/* +0x000 */
	SnsFbPermOutEntry entries[12];	/* +0x004 */
};

struct SnsFbPermCheckOut {
	int count;			/* +0x000 */
	char grantedList[0x100];	/* +0x004 */
	char deniedList[0x100];		/* +0x104 */
};

namespace sce {
namespace Np {
namespace SnsFb {

/* Permission linked list node (vtable 0x8153CE40, sizeof == 0x250) */
class SnsFbPermNode : public SnsFbHeapObject {
public:
	SnsFbPermNode() : next(NULL), prev(NULL), granted(0)
	{
		sceClibMemset(name, 0, sizeof(name));
		sceClibMemset(grantUrl, 0, sizeof(grantUrl));
		sceClibMemset(permValue, 0, sizeof(permValue));
	}
	virtual ~SnsFbPermNode() {}

	char name[65];			/* +0x004 */
	char grantUrl[256];		/* +0x045 */
	char permValue[256];		/* +0x145 */
	unsigned char granted;		/* +0x245 */
	unsigned char pad[2];		/* +0x246 */
	SnsFbPermNode *prev;		/* +0x248 */
	SnsFbPermNode *next;		/* +0x24C */
};

/* Permission linked list (vtable 0x8153CE50, sizeof == 0x254) */
class SnsFbPermList {
public:
	SnsFbPermList() : m_count(0) {}
	virtual ~SnsFbPermList() { Clear(); }

	void Clear(void)
	{
		SnsFbPermNode *cur = m_sentinel.next;
		m_sentinel.next = NULL;
		while (cur != NULL) {
			SnsFbPermNode *next = cur->next;
			delete cur;
			cur = next;
		}
		m_count = 0;
	}

	SnsFbPermNode *FindOrAdd(const char *permName)
	{
		SnsFbPermNode *cur = m_sentinel.next;
		while (cur != NULL) {
			if (sceClibStrncmp(cur->name, permName, 64) == 0) {
				return cur;
			}
			cur = cur->next;
		}
		SnsFbPermNode *tail = &m_sentinel;
		for (cur = m_sentinel.next; cur != NULL; cur = cur->next) {
			tail = cur;
		}
		SnsFbPermNode *node = new SnsFbPermNode();
		if (node == NULL) {
			return NULL;
		}
		sceClibStrncpy(node->name, permName, 64);
		tail->next = node;
		node->prev = tail;
		return node;
	}

	int Parse(const char *keys)
	{
		char token[65];
		int idx = 0;

		m_count = 0;
		Clear();
		while (keys[idx] != '\0') {
			while ((sceClibLookCtypeTable(keys[idx]) & 8) != 0 || keys[idx] == ',') {
				idx++;
			}
			if (keys[idx] == '\0') {
				break;
			}
			int end = idx;
			while (keys[end] != '\0' && (sceClibLookCtypeTable(keys[end]) & 8) == 0 &&
			       keys[end] != ',') {
				end++;
			}
			int len = end - idx;
			if (len > 64) {
				len = 64;
			}
			token[0] = '\0';
			sceClibStrncat(token, keys + idx, len);
			token[len] = '\0';
			SnsFbPermNode *node = FindOrAdd(token);
			if (node != NULL) {
				node->grantUrl[0] = '\0';
				node->permValue[0] = '\0';
				node->granted = 0;
			}
			m_count++;
			idx = end;
		}
		return m_count;
	}

	SnsFbPermNode m_sentinel;	/* +0x004..+0x253 */
	int m_count;			/* +0x254 */
};

} /* namespace SnsFb */
} /* namespace Np */
} /* namespace sce */

extern int npSnsFbRegGetAccount(char *account);
extern int npSnsFbRegGetSession(char *sessionKey, char *sessionSecret, char *uid);
extern int npSnsFbRegGetShareSettings(int *shareTrophy, int *sharePurchase,
				      int *shareRating, int *gameIntegrations);
extern int npSnsFbCheckAccountLink(int ctxId, int *outLinked, int *outAllowed);
extern int npSnsFbIsAccountLinked(void);
extern int npSnsFbGetSharePurchase(int *outFlag);
extern int npSnsFbGetShareRating(int *outFlag);

extern int npSnsFbReqAcquire(int ctxId, SnsFbUtilReq **outReq);
extern void npSnsFbReqRelease(SnsFbUtilReq *req);
extern int npSnsFbReqSetAccountReqId(int ctxId, int reqId);
extern int npSnsFbReqClearAccountReqId(int ctxId);
extern int npSnsFbReqCheckState(int ctxId);
extern int npSnsFbReqFilterResult(int err, int ctxId);
extern int npSnsFbMapHttpError(int statusCode);
extern int npSnsFbMapSysError(int err);

extern "C" {
int npSnsFbFeedClientCreate(void **outClient);
int npSnsFbFeedClientDestroy(void *client);
}

extern int npSnsFbFeedClientPost(void *client, const void *cfg,
				 const char *sessionKey, const char *message,
				 const char *attachment, const char *actionLinks,
				 int optA, int optB, int *outHttpStatus);

extern int npSnsFbFormatPurchaseAttachment(paf::string *outJson, const char *title, int reserved,
					   int isHd, const char *imageUrl, int mediaType, int isRent);
extern int npSnsFbFormatActionLinks(paf::string *outJson, int *outHasLinks, int enable);
extern int npSnsFbFormatRatingAttachment(paf::string *outJson, const char *title,
					 const char *imageUrl, unsigned int rating);
extern int npSnsFbFormatRatingActionLinks(paf::string *outJson, int *outHasLinks, int enable);

extern int npSnsFbQueryPermissionsRest(int ctxId, const char *sessionKey, const char *sessionSecret,
				       int localeIdx, void *listPtr, char *errBuf,
				       SceSize errSize, int *outErrorCode);
extern int npSnsFbQueryPermissionsFql(int ctxId, const char *accessToken, const char *uid,
				      void *listPtr, char *errBuf,
				      SceSize errSize, int *outErrorCode);
extern int npSnsFbProxyAuthorize(int ctxId, const char *sessionKey, const char *sessionSecret,
				 const char *proxiedAppId, const char *remoteAppId,
				 const char *permissions, void *outToken, SceUInt64 *outExpiry,
				 char *errBuf, SceSize errSize, int *outErrorCode);

static const char kFbGraphAppKey[] = "5a50948ea6da096edbba782aad6cbbb4";
static const char kFbGraphAppSecret[] = "5d0c42e44385e46c8ef90354f07baf0f";

static __attribute__((noinline)) int feedPostInternal(int ctxId, const char *sessionKey,
						      const char *message, const char *attachment,
						      const char *actionLinks, int optA, int optB,
						      int *outHttpStatus)
{
	SnsFbFeedConfig cfg;
	SnsFbUtilReq *req = NULL;
	void *client = NULL;
	int httpStatus = 0;
	int ret;

	cfg.appKey = kFbGraphAppKey;
	cfg.appSecret = kFbGraphAppSecret;
	cfg.flags = 0x2000;
	cfg.tmplId = g_snsFbHttpSubTmplId;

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
			ret = npSnsFbMapSysError(npSnsFbFeedClientCreate(&client));
			if (ret >= 0) {
				ret = npSnsFbReqSetAccountReqId(ctxId, reinterpret_cast<int>(client));
				if (ret >= 0) {
					ret = npSnsFbReqCheckState(ctxId);
					if (ret >= 0) {
						int raw = npSnsFbFeedClientPost(
							client, &cfg, sessionKey, message,
							attachment, actionLinks, optA, optB,
							&httpStatus);
						ret = npSnsFbMapSysError(raw);
						if (ret < 0) {
							if (outHttpStatus != NULL) {
								*outHttpStatus = httpStatus;
							}
							if (ret == -2141875189 && httpStatus != 0) {
								ret = npSnsFbMapHttpError(httpStatus);
							}
						}
					}
				}
			}
		}
	}
	npSnsFbReqClearAccountReqId(ctxId);
	if (req != NULL) {
		npSnsFbReqRelease(req);
		req = NULL;
	}
	if (client != NULL) {
		npSnsFbMapSysError(npSnsFbFeedClientDestroy(client));
	}
	return npSnsFbReqFilterResult(ret, ctxId);
}

int npSnsFbPostFeed(int ctxId, const char *message, const char *link,
		    const char *picture, const char *name, const char *caption,
		    int *outResult)
{
	SnsFbSessionData session;
	int linked = 0;
	int allowed = 0;

	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	int ret = npSnsFbCheckAccountLink(ctxId, &linked, &allowed);
	if (ret < 0) {
		return ret;
	}
	if (linked == 0) {
		return NP_SNS_FB_ERROR_NOT_SIGNED_IN;
	}
	if (allowed == 0) {
		return NP_SNS_FB_ERROR_RESTRICTED;
	}
	sceClibMemset(&session, 0, sizeof(session));
	ret = npSnsFbRegGetSession(session.sessionKey, session.sessionSecret, session.uid);
	if (ret < 0) {
		return ret;
	}
	if (session.sessionKey[0] == '\0') {
		return NP_SNS_FB_ERROR_NO_ACCOUNT;
	}
	SnsFbUtilReq *req = NULL;
	ret = npSnsFbReqAcquire(ctxId, &req);
	if (ret >= 0 && req->reqStateC != 0) {
		req->reqStateC = 0;
	}
	if (req != NULL) {
		npSnsFbReqRelease(req);
		req = NULL;
	}
	if (ret < 0) {
		return ret;
	}
	ret = feedPostInternal(ctxId, session.sessionKey, message, link, picture,
			       reinterpret_cast<int>(name), reinterpret_cast<int>(caption),
			       outResult);
	return (ret < 0) ? ret : 0;
}

int npSnsFbPostTrophy(int ctxId, int titleId, const char *trophySet, int flag,
		      int trophyId, int grade, int count, int options, int *outHttpStatus)
{
	paf::string attachment;
	paf::string actionLinks;
	int httpStatus = 0;
	int hasLinks = 0;
	int shareEnabled = 0;

	if (npSnsFbIsAccountLinked() == 0) {
		if (outHttpStatus != NULL) {
			*outHttpStatus = httpStatus;
		}
		return NP_SNS_FB_ERROR_NO_ACCOUNT;
	}
	int ret = npSnsFbGetSharePurchase(&shareEnabled);
	if (ret >= 0) {
		if (shareEnabled == 0) {
			ret = NP_SNS_FB_ERROR_DISABLED;
		} else {
			const char *title = (trophySet != NULL) ? trophySet : "";
			ret = npSnsFbFormatPurchaseAttachment(&attachment, title, flag, trophyId,
							      reinterpret_cast<const char *>(grade),
							      count, options);
			if (ret >= 0) {
				ret = npSnsFbFormatActionLinks(&actionLinks, &hasLinks, titleId);
				if (ret >= 0) {
					const char *links = (hasLinks == 1) ? actionLinks.c_str() : NULL;
					ret = npSnsFbPostFeed(ctxId, NULL, attachment.c_str(), links,
							      NULL, NULL, &httpStatus);
					if (ret >= 0) {
						return 0;
					}
				}
			}
		}
	}
	if (outHttpStatus != NULL) {
		*outHttpStatus = httpStatus;
	}
	return ret;
}

int npSnsFbPostPurchase(int ctxId, int titleId, const char *productId, int rating,
			int options, int *outHttpStatus)
{
	paf::string attachment;
	paf::string actionLinks;
	int httpStatus = 0;
	int hasLinks = 0;
	int shareEnabled = 0;

	if (npSnsFbIsAccountLinked() == 0) {
		if (outHttpStatus != NULL) {
			*outHttpStatus = httpStatus;
		}
		return NP_SNS_FB_ERROR_NO_ACCOUNT;
	}
	int ret = npSnsFbGetShareRating(&shareEnabled);
	if (ret >= 0) {
		if (shareEnabled == 0) {
			ret = NP_SNS_FB_ERROR_DISABLED;
		} else {
			const char *title = (productId != NULL) ? productId : "";
			ret = npSnsFbFormatRatingAttachment(&attachment, title,
							    reinterpret_cast<const char *>(rating),
							    static_cast<unsigned int>(options));
			if (ret >= 0) {
				ret = npSnsFbFormatRatingActionLinks(&actionLinks, &hasLinks, titleId);
				if (ret >= 0) {
					const char *links = (hasLinks == 1) ? actionLinks.c_str() : NULL;
					ret = npSnsFbPostFeed(ctxId, NULL, attachment.c_str(), links,
							      NULL, NULL, &httpStatus);
					if (ret >= 0) {
						return 0;
					}
				}
			}
		}
	}
	if (outHttpStatus != NULL) {
		*outHttpStatus = httpStatus;
	}
	return ret;
}

extern int npSnsFbGetShareTrophy(int *outFlag);
extern int npSnsFbJsonEscape(const char *src, char *dst, int dstSize, int *outLen);

struct SnsFbTrophyBatchItem {
	int hidden;
	int grade;
	const char *name;
	const char *detail;
};

static int snsFbLookupLiveAreaString(uint32_t msgId, paf::wstring *outStr)
{
	paf::Plugin *plugin = paf::Plugin::Find("livearea_plugin");
	if (plugin == NULL)
		return NP_SNS_FB_ERROR_INTERNAL;
	paf::IDParam id(msgId);
	const wchar_t *text = plugin->GetString(id);
	outStr->assign(text, (text != NULL) ? sce_paf_wcslen(text) : 0);
	return 0;
}

static __attribute__((noinline)) void snsFbNotifyLoginFailed()
{
	paf::Plugin *impose = paf::Plugin::Find("impose_plugin");
	if (impose == NULL)
		return;
	ImposePluginInterface *iface =
		static_cast<ImposePluginInterface *>(impose->GetInterface(1));
	if (iface == NULL)
		return;

	paf::wstring msg;
	if (snsFbLookupLiveAreaString(0x048E6010u, &msg) < 0)
		return;

	ImposeNotice notice;
	notice.message = msg.c_str();
	iface->showNotice(&notice);
}

static int snsFbCalcTrophyBatchCaptionLen(const SnsFbTrophyBatchItem *items, int itemCount)
{
	int hiddenCount = 0;
	int totalLen = 0;
	for (int i = 0; i < itemCount; i++) {
		if (items[i].hidden != 0)
			hiddenCount++;
	}
	if (hiddenCount == 1 && itemCount == 1)
		return 0;
	if (hiddenCount > 0)
		totalLen = 64;
	for (int i = 0; i < itemCount; i++) {
		if (items[i].hidden == 0 && items[i].name != NULL) {
			totalLen += static_cast<int>(sceClibStrnlen(items[i].name, 0x80u));
			if (items[i].detail != NULL)
				totalLen += static_cast<int>(sceClibStrnlen(items[i].detail, 0x400u)) + 32;
			else
				totalLen += 33;
		}
	}
	return (totalLen > 1000) ? 1000 : totalLen;
}

static __attribute__((noinline)) int snsFbCalcTrophyBatchBufSize(const char *titleName, const char *iconUrl,
				       const SnsFbTrophyBatchItem *items, int itemCount)
{
	if (titleName == NULL || iconUrl == NULL || items == NULL)
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	int titleLen = static_cast<int>(sceClibStrnlen(titleName, 0x80u));
	int iconLen = static_cast<int>(sceClibStrnlen(iconUrl, 0x400u));
	return titleLen + 2 * iconLen + snsFbCalcTrophyBatchCaptionLen(items, itemCount) + 448;
}

static __attribute__((noinline)) paf::wstring snsFbFormatCountWstring(unsigned int count)
{
	char buf[8];
	sce_paf_memset(buf, 0, sizeof(buf));
	paf::wstring out(L"");
	if (count <= 10u) {
		sceClibSnprintf(buf, sizeof(buf), "%d", count);
		paf::string utf8(buf);
		paf::wstring wide;
		paf::common::Utf8ToUtf16(utf8, &wide, 0);
		out = wide;
	}
	return out;
}

static int snsFbFormatTrophyBatchDetails(const SnsFbTrophyBatchItem *items, int itemCount,
					 char *dst, int dstSize, int *outHasHidden)
{
	*outHasHidden = 0;
	if (dst == NULL || dstSize <= 0)
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;

	int hiddenCount = 0;
	for (int i = 0; i < itemCount; i++) {
		if (items[i].hidden != 0)
			hiddenCount++;
	}
	if (hiddenCount == 1 && itemCount == 1)
		return 0;

	char *cur = dst;
	int rem = dstSize;
	if (hiddenCount > 0) {
		paf::wstring hiddenFmt;
		int ret = snsFbLookupLiveAreaString(0xD89D9FDFu, &hiddenFmt);
		if (ret < 0)
			return ret;
		paf::wstring countW = snsFbFormatCountWstring(static_cast<unsigned int>(hiddenCount));
		paf::wstring formatted;
		*outHasHidden = 1;
		formatted = shellFormatText(hiddenFmt.c_str(), countW.c_str(),
					    L"", L"", L"", L"", L"", L"", L"", L"", L"", L"");
		paf::string utf8;
		paf::common::Utf16ToUtf8(formatted, &utf8);
		int n = sceClibSnprintf(cur, static_cast<SceSize>(rem), "(%s)", utf8.c_str());
		if (n < 0)
			return NP_SNS_FB_ERROR_OUT_OF_MEMORY;
		cur += n;
		rem -= n;
		if (rem <= 0) {
			if (dstSize > 6) {
				char *p = dst + dstSize - 1;
				if (*p == '\0')
					p--;
				*p = '\0';
				*(p - 1) = '\0';
				p -= 2;
				for (int j = 0; j < 3 && (static_cast<unsigned char>(*p) & 0xC0u) == 0x80u; j++)
					*p-- = '\0';
				p[0] = '.';
				p[1] = '.';
				p[2] = '.';
			}
			return 0;
		}
	}

	for (int i = 0; i < itemCount; i++) {
		if (items[i].hidden != 0)
			continue;
		uint32_t gradeId = 0xB6398A70u; /* Bronze */
		if (items[i].grade == 1)
			gradeId = 0x73394904u; /* Platinum */
		else if (items[i].grade == 2)
			gradeId = 0x783FEE2Eu; /* Gold */
		else if (items[i].grade == 3)
			gradeId = 0x9E13A191u; /* Silver */

		paf::wstring gradeName;
		int ret = snsFbLookupLiveAreaString(gradeId, &gradeName);
		if (ret < 0)
			return ret;
		paf::string nameStr((items[i].name != NULL) ? items[i].name : "");
		paf::wstring nameW;
		paf::common::Utf8ToUtf16(nameStr, &nameW, 0);
		paf::string detailUtf8;
		paf::common::Utf16ToUtf8(nameW, &detailUtf8);
		paf::string gradeUtf8;
		paf::common::Utf16ToUtf8(gradeName, &gradeUtf8);
		const char *sep = (cur != dst) ? ", " : "";
		int n = sceClibSnprintf(cur, static_cast<SceSize>(rem), "%s%s (%s)",
					sep, detailUtf8.c_str(), gradeUtf8.c_str());
		if (n < 0)
			return NP_SNS_FB_ERROR_OUT_OF_MEMORY;
		cur += n;
		rem -= n;
		if (rem <= 0)
			break;
	}
	return 0;
}

static int snsFbFormatTrophyBatchAttachment(char *dst, int dstSize, const char *titleName,
					    const char *iconUrl,
					    const SnsFbTrophyBatchItem *items, int itemCount)
{
	if (itemCount <= 0 || itemCount > 10 || items == NULL || titleName == NULL ||
	    dst == NULL || dstSize <= 0)
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;

	paf::string titleUtf8(titleName);
	paf::wstring titleW;
	paf::common::Utf8ToUtf16(titleUtf8, &titleW, 0);

	paf::wstring headlineFmt;
	int ret = 0;
	if (itemCount == 1 && items[0].hidden != 0) {
		ret = snsFbLookupLiveAreaString(0x084C2F87u, &headlineFmt);
		if (ret < 0)
			return ret;
		paf::wstring hiddenLabel;
		ret = snsFbLookupLiveAreaString(0x93A15826u, &hiddenLabel);
		if (ret < 0)
			return ret;
		headlineFmt = shellFormatText(L"%1\n(%2)", headlineFmt.c_str(),
					      hiddenLabel.c_str(), L"", L"", L"", L"", L"",
					      L"", L"", L"", L"");
	} else if (itemCount == 1 && items[0].grade == 1) {
		ret = snsFbLookupLiveAreaString(0x073045E0u, &headlineFmt);
		if (ret < 0)
			return ret;
	} else {
		ret = snsFbLookupLiveAreaString(0x084C2F87u, &headlineFmt);
		if (ret < 0)
			return ret;
	}

	paf::wstring headlineW;
	if (itemCount == 1) {
		headlineW = shellFormatText(headlineFmt.c_str(), titleW.c_str(),
					    L"", L"", L"", L"", L"", L"", L"", L"", L"", L"");
	} else {
		char countBuf[16];
		sceClibSnprintf(countBuf, sizeof(countBuf), "%d", itemCount);
		paf::string countStr(countBuf);
		paf::wstring countW;
		paf::common::Utf8ToUtf16(countStr, &countW, 0);
		headlineW = shellFormatText(headlineFmt.c_str(), titleW.c_str(), countW.c_str(),
					    L"", L"", L"", L"", L"", L"", L"", L"", L"");
	}

	int captionLen = snsFbCalcTrophyBatchCaptionLen(items, itemCount);
	char *captionBuf = NULL;
	int hasHidden = 0;
	if (captionLen > 0) {
		captionBuf = static_cast<char *>(
			sce::Np::SnsFb::snsFbMalloc(static_cast<SceSize>(captionLen + 1)));
		if (captionBuf == NULL)
			return NP_SNS_FB_ERROR_OUT_OF_MEMORY;
		sceClibMemset(captionBuf, 0, static_cast<SceSize>(captionLen + 1));
		ret = snsFbFormatTrophyBatchDetails(items, itemCount, captionBuf, captionLen,
						    &hasHidden);
		if (ret < 0) {
			sce::Np::SnsFb::snsFbFree(captionBuf);
			return ret;
		}
	}

	paf::string headlineUtf8;
	paf::common::Utf16ToUtf8(headlineW, &headlineUtf8);
	int pos = sceClibSnprintf(dst, static_cast<SceSize>(dstSize), "{\"name\":\"");
	if (pos < 0) {
		if (captionBuf != NULL)
			sce::Np::SnsFb::snsFbFree(captionBuf);
		return NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}

	int escLen = 0;
	ret = npSnsFbJsonEscape(headlineUtf8.c_str(), dst + pos, dstSize - pos, &escLen);
	if (ret >= 0) {
		pos += escLen;
		int n = sceClibSnprintf(dst + pos, static_cast<SceSize>(dstSize - pos),
					"\",\"caption\":\"");
		if (n < 0) {
			ret = NP_SNS_FB_ERROR_OUT_OF_MEMORY;
		} else {
			pos += n;
			if (captionBuf != NULL) {
				ret = npSnsFbJsonEscape(captionBuf, dst + pos, dstSize - pos,
							&escLen);
				if (ret >= 0)
					pos += escLen;
			}
		}
	}
	if (ret >= 0) {
		const char *url = (iconUrl != NULL) ? iconUrl : "";
		int n = sceClibSnprintf(dst + pos, static_cast<SceSize>(dstSize - pos),
					"\",\"media\":[{\"href\":\"%s\",\"src\":\"%s\",\"type\":\"image\"}]}",
					url, url);
		if (n < 0)
			ret = NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}

	if (captionBuf != NULL)
		sce::Np::SnsFb::snsFbFree(captionBuf);
	return (ret < 0) ? ret : 0;
}

int npSnsFbPostTrophyBatch(int ctxId, const char *titleName, const char *iconUrl,
			   const void *itemsPtr, int itemCount, int *outFbError)
{
	const SnsFbTrophyBatchItem *items =
		static_cast<const SnsFbTrophyBatchItem *>(itemsPtr);
	if (itemCount == 0 || itemCount > 10 || items == NULL)
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;

	char *attachment = NULL;
	int fbErr = 0;
	int shareEnabled = 0;
	int ret = 0;

	if (npSnsFbIsAccountLinked() == 0) {
		ret = NP_SNS_FB_ERROR_NO_ACCOUNT;
	} else {
		ret = npSnsFbGetShareTrophy(&shareEnabled);
		if (ret >= 0) {
			if (shareEnabled == 0) {
				ret = NP_SNS_FB_ERROR_DISABLED;
			} else {
				const char *title = (titleName != NULL) ? titleName : "";
				const char *icon = (iconUrl != NULL) ? iconUrl : "";
				int bufSize = snsFbCalcTrophyBatchBufSize(title, icon, items,
									  itemCount);
				if (bufSize <= 0)
					return NP_SNS_FB_ERROR_INTERNAL;
				attachment = static_cast<char *>(
					sce::Np::SnsFb::snsFbMalloc(static_cast<SceSize>(bufSize)));
				if (attachment == NULL)
					return NP_SNS_FB_ERROR_OUT_OF_MEMORY;
				sceClibMemset(attachment, 0, static_cast<SceSize>(bufSize));
				ret = snsFbFormatTrophyBatchAttachment(attachment, bufSize,
								       title, iconUrl,
								       items, itemCount);
				if (ret >= 0) {
					ret = npSnsFbPostFeed(ctxId, NULL, attachment, NULL,
							      NULL, NULL, &fbErr);
					if (ret >= 0)
						ret = 0;
				}
			}
		}
	}

	if (outFbError != NULL)
		*outFbError = fbErr;
	if (attachment != NULL)
		sce::Np::SnsFb::snsFbFree(attachment);
	if (ret == -2141875191) /* 0x80559409 */
		snsFbNotifyLoginFailed();
	return ret;
}

int npSnsFbGetSettings(int ctxId, int flag, const char *keys, void *outBuf,
		       char *errBuf, int errSize, int extra)
{
	SnsFbSessionData session;

	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	sceClibMemset(&session, 0, sizeof(session));
	int ret = npSnsFbRegGetSession(session.sessionKey, session.sessionSecret, session.uid);
	if (ret < 0) {
		return ret;
	}
	if (session.sessionKey[0] == '\0') {
		return NP_SNS_FB_ERROR_NO_ACCOUNT;
	}
	sce::Np::SnsFb::SnsFbPermList list;
	if (list.Parse(keys) == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	ret = npSnsFbQueryPermissionsRest(ctxId, session.sessionKey, session.sessionSecret,
					  flag, &list, errBuf, static_cast<SceSize>(errSize),
					  reinterpret_cast<int *>(extra));
	if (ret < 0) {
		return ret;
	}
	SnsFbPermQueryOut *out = static_cast<SnsFbPermQueryOut *>(outBuf);
	out->count = 0;
	int idx = 0;
	for (sce::Np::SnsFb::SnsFbPermNode *cur = list.m_sentinel.next;
	     cur != NULL && idx < 12; cur = cur->next) {
		sceClibMemset(out->entries[idx].grantUrl, 0, sizeof(out->entries[idx].grantUrl));
		sceClibMemset(out->entries[idx].permName, 0, sizeof(out->entries[idx].permName));
		sceClibStrncpy(out->entries[idx].grantUrl, cur->grantUrl, 0xFF);
		sceClibStrncpy(out->entries[idx].permName, cur->permValue, 0xFF);
		out->entries[idx].granted = cur->granted;
		out->count++;
		idx++;
	}
	(void)flag;
	return 0;
}

int npSnsFbSetSettings(int ctxId, const void *params, const char *keys, void *outBuf,
		       char *errBuf, int errSize, int extra)
{
	SnsFbSessionData session;

	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	sceClibMemset(&session, 0, sizeof(session));
	int ret = npSnsFbRegGetSession(session.sessionKey, session.sessionSecret, session.uid);
	if (ret < 0) {
		return ret;
	}
	if (session.sessionKey[0] == '\0') {
		return NP_SNS_FB_ERROR_NO_ACCOUNT;
	}
	sce::Np::SnsFb::SnsFbPermList list;
	if (list.Parse(keys) == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	ret = npSnsFbQueryPermissionsFql(ctxId, static_cast<const char *>(params), session.uid,
					 &list, errBuf, static_cast<SceSize>(errSize),
					 reinterpret_cast<int *>(extra));
	if (ret < 0) {
		return ret;
	}
	SnsFbPermCheckOut *out = static_cast<SnsFbPermCheckOut *>(outBuf);
	out->count = 0;
	sceClibMemset(out->grantedList, 0, sizeof(out->grantedList));
	sceClibMemset(out->deniedList, 0, sizeof(out->deniedList));
	int firstGranted = 1;
	int firstDenied = 1;
	for (sce::Np::SnsFb::SnsFbPermNode *cur = list.m_sentinel.next; cur != NULL; cur = cur->next) {
		if (cur->granted != 0) {
			if (!firstGranted) {
				sceClibStrncat(out->grantedList, ",", 1);
			}
			sceClibStrncat(out->grantedList, cur->name, 65);
			firstGranted = 0;
		} else {
			if (!firstDenied) {
				sceClibStrncat(out->deniedList, ",", 1);
			}
			sceClibStrncat(out->deniedList, cur->name, 65);
			firstDenied = 0;
		}
	}
	return 0;
}

int npSnsFbPostWallMessage(int ctxId, int reqId, int targetId, int flags,
			   void *outBuf, char *errBuf, int errSize, int extra)
{
	SnsFbSessionData session;

	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	sceClibMemset(&session, 0, sizeof(session));
	int ret = npSnsFbRegGetSession(session.sessionKey, session.sessionSecret, session.uid);
	if (ret < 0) {
		return ret;
	}
	if (session.sessionKey[0] == '\0') {
		return NP_SNS_FB_ERROR_NO_ACCOUNT;
	}
	char *base = static_cast<char *>(outBuf);
	ret = npSnsFbProxyAuthorize(ctxId, session.sessionKey, session.sessionSecret,
				    reinterpret_cast<const char *>(reqId),
				    reinterpret_cast<const char *>(targetId),
				    reinterpret_cast<const char *>(flags),
				    base + 8, reinterpret_cast<SceUInt64 *>(base),
				    errBuf, static_cast<SceSize>(errSize),
				    reinterpret_cast<int *>(extra));
	return (ret < 0) ? ret : 0;
}

int npSnsFbPostWallPhoto(int ctxId, int reqId, int targetId, int flags,
			 void *outBuf, char *errBuf, int errSize, int extra)
{
	char account[320];
	SnsFbSessionData session;
	SnsFbPermCheckOut permOut;
	int linked = 0;
	int allowed = 0;
	int enabled = 0;

	memset(&permOut, 0, sizeof(permOut));
	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	int ret = npSnsFbCheckAccountLink(ctxId, &linked, &allowed);
	if (ret < 0) {
		return ret;
	}
	if (linked == 0) {
		return NP_SNS_FB_ERROR_NOT_SIGNED_IN;
	}
	if (allowed == 0) {
		return NP_SNS_FB_ERROR_RESTRICTED;
	}
	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NO_ACCOUNT;
	}
	sceClibMemset(account, 0, sizeof(account));
	if (npSnsFbRegGetAccount(account) < 0 || account[0] == '\0') {
		return NP_SNS_FB_ERROR_NO_ACCOUNT;
	}
	ret = npSnsFbRegGetShareSettings(NULL, NULL, NULL, &enabled);
	if (ret < 0) {
		return ret;
	}
	if (enabled == 0) {
		return NP_SNS_FB_ERROR_DISABLED;
	}
	sceClibMemset(&session, 0, sizeof(session));
	ret = npSnsFbRegGetSession(session.sessionKey, session.sessionSecret, session.uid);
	if (ret < 0) {
		return ret;
	}
	if (session.sessionKey[0] == '\0') {
		return NP_SNS_FB_ERROR_NO_ACCOUNT;
	}
	SnsFbUtilReq *req = NULL;
	ret = npSnsFbReqAcquire(ctxId, &req);
	if (ret >= 0 && req->reqStateC != 0) {
		req->reqStateC = 0;
	}
	if (req != NULL) {
		npSnsFbReqRelease(req);
		req = NULL;
	}
	if (ret < 0) {
		return ret;
	}
	char *base = static_cast<char *>(outBuf);
	ret = npSnsFbPostWallMessage(ctxId, reqId, targetId, 0, outBuf, errBuf, errSize, extra);
	if (ret < 0) {
		return ret;
	}
	const char *perms = reinterpret_cast<const char *>(flags);
	if (perms == NULL || perms[0] == '\0') {
		return 0;
	}
	req = NULL;
	ret = npSnsFbReqAcquire(ctxId, &req);
	if (ret >= 0 && req->reqStateC != 0) {
		req->reqStateC = 0;
	}
	if (req != NULL) {
		npSnsFbReqRelease(req);
		req = NULL;
	}
	if (ret < 0) {
		return ret;
	}
	ret = npSnsFbSetSettings(ctxId, base + 8, perms, &permOut, errBuf, errSize, extra);
	if (ret < 0) {
		return ret;
	}
	if (sceClibStrnlen(permOut.deniedList, sizeof(permOut.deniedList)) != 0) {
		return NP_SNS_FB_ERROR_DENIED;
	}
	return 0;
}
