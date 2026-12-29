/*
 * NearGiftServerApi interface and gift XML/condition types shared by
 * SceNearAutoCheckin (NPXS10025) and SceNear (NPXS10000).
 * Verified from NPXS10025 W18-W21 (0x81024b8e..0x8102b8f2).
 */
#ifndef VSH_APP_NEAR_GIFT_SERVER_API_H
#define VSH_APP_NEAR_GIFT_SERVER_API_H

#include <scetypes.h>
#include <std/list>
#include <std/string>
#include <std/vector>
#include "near_core_internal.h"

#define NEAR_GIFT_SERVER_ERR_BASE	0x80106900u
#define NEAR_GIFT_ERR_BAD_DATA		((int)0x80106907)
#define NEAR_GIFT_ERR_NO_UNITS		((int)0x80106977)
#define NEAR_GIFT_ERR_NOT_FOUND		((int)0x80106974)
#define NEAR_GIFT_ERR_DB_MISMATCH	((int)0x80106975)
#define NEAR_GIFT_ERR_BAD_COND		((int)0x8010451E)

struct NearGiftSummary {
	SceUInt8 slot;
	paf::string npCommId;
	int giftId;
	paf::string titleId;
	bool limited;
	int qty;
	paf::string expire;
	paf::string condition;

	NearGiftSummary() : slot(0), giftId(0), limited(true), qty(0) {}
};

struct NearUserGiftList {
	paf::string jid;
	paf::list<NearGiftSummary> gifts;
};

struct NearGiftDetail {
	SceUInt8 slot;
	paf::string npCommId;
	int giftId;
	paf::string titleId;
	bool limited;
	int qty;
	paf::string expire;
	paf::string condition;
	paf::string info;
	paf::vector<SceUInt8> iconData;

	NearGiftDetail() : slot(0), giftId(0), limited(true), qty(0) {}
};

struct NearTakenGift {
	SceUInt8 slot;
	paf::string npCommId;
	int giftId;
	paf::string titleId;
	paf::vector<SceUInt8> payloadData;

	NearTakenGift() : slot(0), giftId(0) {}
};

struct NearGiftTransferLog {
	SceUInt8 type;
	float lat;
	float lon;
	const char *date;
	float accuracy;
	SceInt64 elapsedSec;
};

struct NearGiftCondition {
	SceUInt32 playerRelation;
	paf::string toTime;
	SceUInt16 radius;
	SceUInt16 duration;
	SceUInt8 probability;
	SceUInt8 shareMode;
	bool isV2;

	NearGiftCondition()
		: playerRelation(0), radius(0), duration(0)
		, probability(0), shareMode(0), isV2(false)
	{
	}
};

struct NearGiftInfo {
	paf::string title;
	paf::string desc;
	paf::vector<SceUInt8> extra;
	bool hasLangs;
	SceInt8 langIds[6];
	paf::string titles[6];
	paf::string descs[6];

	NearGiftInfo();
};

struct NearGiftProgress {
	SceUInt32 bytes;
	SceUInt32 total;
};

/* Base64 gift condition & info encoders/decoders (0x81025e0e, 0x81025f72, 0x810264a8). */
int nearEncodeGiftCondition(const NearGiftCondition *cond, SceUInt32 sdkVersion,
			    paf::string *outBase64);
int nearDecodeGiftCondition(NearGiftCondition *outCond, const paf::string &base64);
int nearEncodeGiftInfo(const NearGiftInfo *info, paf::string *outBase64);
int nearDecodeGiftInfo(NearGiftInfo *outInfo, const paf::string &base64);

/* Dummy/debug gift file path helpers (W38 0x8104fd92..0x81050a00). */
int nearGetDummyGiftBasePath(const char *ownerJid, const char *npCommId, int giftId,
			     paf::string *outPath);
int nearGetDummyGiftIconPath(const char *ownerJid, const char *npCommId, int giftId,
			     paf::string *outPath);
int nearGetDummyGiftDataPath(const char *ownerJid, const char *npCommId, int giftId,
			     paf::string *outPath);
int nearEnsureDummyGiftDir(const char *ownerJid, const char *npCommId);
int nearRemoveDummyGiftDir(const char *ownerJid);

class NearGiftServerApi {
public:
	virtual int Initialize();
	virtual int Connect(NearXmlHttpRequest *http, bool useHttps);
	virtual int Disconnect(NearXmlHttpRequest *http);
	virtual int PutGift(NearXmlHttpRequest *http, const char *ticket, const char *ticketJid,
			    SceUInt8 slot, const char *npCommId, int giftId, const char *titleId,
			    bool limited, int qty, const char *expire, const char *condition,
			    const char *info, const void *iconData, SceSize iconSize,
			    const void *payloadData, SceSize payloadSize);
	virtual int DeleteGift(NearXmlHttpRequest *http, const char *ticket, const char *ticketJid,
			       SceUInt8 slot, const char *npCommId, int giftId);
	virtual int GetMultiGiftList(NearXmlHttpRequest *http,
				     const paf::list<paf::string> *jids,
				     bool requireCondition,
				     paf::list<NearUserGiftList> *outList);
	virtual int GetGiftInfo(NearXmlHttpRequest *http, const char *jid, SceUInt8 slot,
				const char *npCommId, int giftId, NearGiftDetail *outDetail);
	virtual int TakeGift(NearXmlHttpRequest *http, const char *ticket, const char *ticketJid,
			     const char *jid, SceUInt8 slot, const char *npCommId, int giftId,
			     const NearGiftTransferLog *log, NearTakenGift *outGift);
	virtual int GetProgress(NearXmlHttpRequest *http, NearGiftProgress *outProgress);
	virtual int Abort(NearXmlHttpRequest *http);
	virtual int ComputeSignature(const paf::vector<SceUInt8> &partA,
				     const paf::vector<SceUInt8> &partB,
				     paf::vector<SceUInt8> *outDigest);
	virtual bool VerifySignature(const paf::vector<SceUInt8> &expected,
				     const paf::vector<SceUInt8> &actual);
	virtual ~NearGiftServerApi();
};

/* Gift server API factory (0x81024b8e). */
void *nearGetGiftServerApi(bool useDummy);

#endif /* VSH_APP_NEAR_GIFT_SERVER_API_H */
