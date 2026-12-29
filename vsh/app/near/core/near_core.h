/*
 * NearCore public facade shared by SceNearAutoCheckin (NPXS10025) and
 * SceNear (NPXS10000).
 */
#ifndef VSH_APP_NEAR_CORE_H
#define VSH_APP_NEAR_CORE_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include "../near_common/near_db_manager.h"
#include "../auto_checkin/auto_checkin.h"

#define NEAR_CORE_ERR_CANCELED		((int)0x80104501)
#define NEAR_CORE_ERR_FAILED		((int)0x80104502)
#define NEAR_CORE_ERR_INVALID_ARG	((int)0x80104503)
#define NEAR_CORE_ERR_NOT_READY		((int)0x80104504)
#define NEAR_CORE_ERR_OUT_OF_MEMORY	((int)0x80104505)
#define NEAR_CORE_ERR_UNSUPPORTED	((int)0x80104506)
#define NEAR_CORE_ERR_PARTIAL_CHECKIN	((int)0x8010451D)

struct NearCoreInitParam {
	bool backgroundMode;
};

struct NearLocationQuery {
	bool useBackground;
	int mode;
	int timeoutSec;
};

struct NearPlaylogQuery {
	int queryType;
	SceUInt32 options[3];
	int filterMode;
	SceUInt32 filterArgs[5];
	int resultCount;
	SceUInt32 trailing[4];
};

typedef SceUInt64 NearPlaylogTitleEntry;

struct NearCheckinRequest {
	paf::vector<NearPlaylogTitleEntry> recentTitles;
	paf::vector<NearPlaylogTitleEntry> extraTitles;
	bool discloseOnlineId;
	bool hasNpTitles;
	bool isAuto;
	int spotState;
	int errorCode;
	paf::string titleId;
};

struct NearDiscoverRequest {
	SceUInt8 header[4];
	SceUInt32 filterWords[3];
	SceUInt32 mode;
	SceUInt32 extra;
	SceUInt32 targetId;
	SceUInt8 reserved[0x81];
	char lastSpotTime[0x81];
	SceUInt8 includeFriends;
	SceUInt8 includeSpots;
	SceUInt8 includeGifts;
	SceUInt8 alignment[3];
	SceUInt8 isAuto;
	SceUInt8 includeExtra;
	SceUInt8 tailPad[2];
};

struct NearUpdateStatusRequest {
	SceUInt32 version;
	SceUInt32 requestType;
	bool discloseOnlineId;
	bool enabled;
	SceUInt8 headerPad[2];
	int remainingSlots;
	int statusCode;
	bool updateItems;
	SceUInt8 itemPad[3];
	NearPlaylogTitleEntry entries[35];
	bool useMiles;
	SceUInt8 tailAlign[3];
};

class NearCore {
public:
	static NearCore *GetInstance();
	virtual ~NearCore();

	int Initialize(const NearCoreInitParam *param);

	/* Location sessions (0x81011d54..0x81011f18) */
	int OpenLocationSession(void **outSession);
	int CloseLocationSession(void **session);
	int AcquireLocation(void **session, const NearLocationQuery *query);
	int CancelLocation(void **session);

	/* Check-in / discovery sessions (0x81011f30..0x8101211e) */
	int OpenCheckinSession(void **outSession);
	int CloseCheckinSession(void **session);
	int ExecuteCheckin(void **session, const NearCheckinRequest *req);
	int CancelCheckin(void **session);

	/* Friend / gift discovery sessions (0x8101211e..0x8101230c) */
	int OpenDiscoverSession(void **outSession);
	int CloseDiscoverSession(void **session);
	int ExecuteDiscover(void **session, NearDiscoverRequest *req);
	int CancelDiscover(void **session);

	/* Playlog request sessions (0x8101230c..0x81012422) */
	int OpenPlaylogSession(void **outSession);
	int ClosePlaylogSession(void **session);
	int ExecutePlaylogQuery(void *session, NearPlaylogQuery *query);
	int GetPlaylogResult(void *session, int index, NearPlaylogTitleEntry *outEntry);
	int CancelPlaylog(void *session);

	/* Status update sessions (0x81012422..0x810124a0) */
	int OpenStatusSession(void **outSession);
	int CloseStatusSession(void **session);
	int ExecuteStatusUpdate(void *session, const NearUpdateStatusRequest *req);
	int CancelStatusUpdate(void *session);

	/* Gift download sessions (0x810124a6..0x8101262a) */
	int OpenGiftDownloadSession(void **outSession);
	int CloseGiftDownloadSession(void **session);
	int DownloadGift(void **session, const NearGiftDownloadParam &param);
	int GetGiftDownloadProgress(void **session, NearGiftDownloadProgress *outProgress);
	int CancelGiftDownload(void **session);

	/* NP title check (0x8101262a) */
	int GetActiveNpTitleCount(int windowDays, int *outCount);

private:
	NearCore();

	static NearCore *s_instance;

	bool m_initialized;
	void *m_opHandler;
	void *m_checkinService;
	near_common::NearDbManager *m_dbMgr;
	void *m_titleMgr;
	void *m_activeSession;
	void *m_giftDownloader;
	bool m_busy;
	void *m_workBuffer;
	void *m_titleFilter;
};

#endif /* VSH_APP_NEAR_CORE_H */
