#ifndef NEAR_PROFILE_H
#define NEAR_PROFILE_H

#include <scetypes.h>
#include <np/np_common.h>
#include <rtc.h>
#include <std/string>
#include <std/list>
#include <allocator/heap_allocator.h>
#include <vsh/app/common/src/dbutil/connection.h>

#define NEAR_PROFILE_ERROR_INVALID_ARG		((int)0x80105501)
#define NEAR_PROFILE_ERROR_NOT_FOUND		((int)0x80105502)
#define NEAR_PROFILE_ERROR_NO_DB		((int)0x80105504)
#define NEAR_PROFILE_ERROR_DISCLOSE_OFF		((int)0x80105505)
#define NEAR_PROFILE_ERROR_NO_DATA		((int)0x80105506)
#define NEAR_PROFILE_ERROR_CANCELED		((int)0x80105507)
#define NEAR_PROFILE_ERROR_INTERNAL		((int)0x80105508)
#define NEAR_PROFILE_ERROR_UNDERAGE		((int)0x80105509)
#define NEAR_PROFILE_ERROR_NO_ACCOUNT		((int)0x8010550A)

#define NP_MANAGER_ERROR_NO_ACCOUNT		((int)0x8055050B)

struct NearProfilePlayLogItem {
	int level;
	char titleId[51];
	char titleName[129];
	char thumbnailPath[128];
};

struct NearProfileSummary {
	int compatibilityScore;
	int numberOfEncounters;
};

struct NearProfileFriendDetail {
	int compatibilityScore;
	int numberOfEncounters;
	SceRtcTick encounterTime;
	char encounterAddress[193];
	int playLogCount;
	NearProfilePlayLogItem playLogs[5];
};

struct NearProfileSelfDetail {
	int numberOfItems;
	int numberOfTitles;
	int numberOfUsers;
	int distanceType;
	int travelDistance;
	bool hideOnlineId;
	SceRtcTick recordTime;
	char address[193];
	int playLogCount;
	NearProfilePlayLogItem playLogs[5];
};

class NearProfileImpl {
public:
	NearProfileImpl();

	int isSelfNpId(const SceNpId *npId, bool *outIsSelf);
	int getFriendSummary(const SceNpId *npId, NearProfileSummary *outSummary);
	int getFriendDetail(const SceNpId *npId, NearProfileFriendDetail *outDetail);
	int checkAvailability();
	int getSelfDetail(NearProfileSelfDetail *outDetail);
	int cancel();

private:
	int closeResources();
	int openResources();
	int calcCompatibility(paf::list<NearProfilePlayLogItem> &friendPlayLogs);
	int getTitleInfo(const char *titleId, paf::string *outName, paf::string *outThumb);
	int getFriendPlayLogs(paf::string userId, paf::list<NearProfilePlayLogItem> *outList, bool withTitleInfo);
	int getFriendUserInfo(paf::string userId, int *outEncounters, SceRtcTick *outTime,
			      char *outAddress, paf::string *outUpdateTime);
	int isOnlineIdHidden(bool *outHidden);
	int getStatusUpdateCount(int *outCount);
	int getSelfTitleInfo(const char *titleId, paf::string *outName, paf::string *outThumb, bool *outPrivate);
	int getSelfPlayLogs(paf::list<NearProfilePlayLogItem> *outList);
	int getLatestSpot(SceRtcTick *outTime, paf::string *outAddress);
	int getDistanceType(int *outType);
	int getSelfStatus(int *outItems, int *outTitles, int *outUsers, int *outDistType, int *outDistance);

	bool m_opened;
	bool m_canceled;
	bool m_alreadyMounted;
	bool m_mountFailed;
	int m_reservedBeforeConnection;
	dbutil::Connection *m_dbConn;
	int m_reservedBeforeHeap;
	paf::memory::HeapAllocator *m_heap;
};

struct NearProfile {
	NearProfileImpl *impl;
};

#endif
