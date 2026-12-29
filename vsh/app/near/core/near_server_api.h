/*
 * NearServerApi interface and XML/TLV payload types shared by
 * SceNearAutoCheckin (NPXS10025) and SceNear (NPXS10000).
 * Verified from NPXS10025 W15-W17 (0x8101ed86..0x810248f4).
 */
#ifndef VSH_APP_NEAR_SERVER_API_H
#define VSH_APP_NEAR_SERVER_API_H

#include <scetypes.h>
#include <std/list>
#include <std/string>
#include <std/vector>
#include "near_core_internal.h"

#define NEAR_SERVER_ERR_BASE	0x80106800u

struct NearPositionEntry {
	double lat;
	double lon;
	paf::string date;
};

struct NearContentPostEntry {
	paf::string type;
	paf::string id;
	int level;
};

struct NearEmotEntry {
	paf::string type;
	paf::string id;
	SceUInt8 level;
	SceUInt8 emot[3];

	NearEmotEntry() : level(0)
	{
		emot[0] = 0;
		emot[1] = 0;
		emot[2] = 0;
	}
};

struct NearEmotInfo {
	bool active;
	paf::list<NearEmotEntry> entries;

	NearEmotInfo() : active(false) {}
};

struct NearContentsStatEntry {
	paf::string type;
	paf::string id;
	int users;
	double level;
	int span;

	NearContentsStatEntry() : users(0), level(0.0), span(0) {}
};

struct NearContentsStatsResult {
	double minLat;
	double minLon;
	double maxLat;
	double maxLon;
	int start;
	int results;
	int total;
	paf::string type;
	paf::string sort;
	paf::vector<NearContentsStatEntry> items;
	paf::vector<NearContentsStatEntry> userJids;
	paf::vector<NearContentsStatEntry> extra;

	NearContentsStatsResult()
		: minLat(0.0), minLon(0.0), maxLat(0.0), maxLon(0.0)
		, start(0), results(0), total(0)
	{
	}
};

struct NearNeighborInfo {
	paf::string jid;
	double lat;
	double lon;
	paf::string date;
	bool hasInfo;
	paf::list<NearEmotEntry> contents;

	NearNeighborInfo() : lat(0.0), lon(0.0), hasInfo(false) {}
};

class NearServerApi {
public:
	virtual int Initialize();
	virtual int Connect(NearXmlHttpRequest *http);
	virtual int Disconnect(NearXmlHttpRequest *http);
	virtual int GetLocalContentsStatistics(NearXmlHttpRequest *http, double lat, double lon,
					       int start, int max, const char *type,
					       const char *sort, NearContentsStatsResult *outResult);
	virtual int GetLocalContentsStatisticsUsers(NearXmlHttpRequest *http, double lat, double lon,
						    int start, int max, const char *type,
						    NearContentsStatsResult *outResult);
	virtual int GetUserLocation(NearXmlHttpRequest *http,
				    const paf::list<paf::string> *jids,
				    paf::list<NearNeighborInfo> *outList);
	virtual int SearchNeighbor(NearXmlHttpRequest *http, double lat, double lon,
				   const char *userId, const char **range, int max,
				   const paf::list<paf::string> *tags,
				   paf::list<NearNeighborInfo> *outList);
	virtual int PostGeoPlayLog(NearXmlHttpRequest *http, const char *ticket,
				   const char *ticketJid,
				   const paf::list<NearPositionEntry> *positions,
				   const paf::list<NearContentPostEntry> *contents);
	virtual int PostLocation(NearXmlHttpRequest *http, const char *ticket,
				 const char *ticketJid,
				 const paf::list<NearPositionEntry> *positions,
				 const paf::list<paf::string> *tags,
				 const NearEmotInfo *info);
	virtual int PostEmptyLocation(NearXmlHttpRequest *http, const char *ticket,
				      const char *ticketJid);
	virtual int Abort(NearXmlHttpRequest *http);
	virtual ~NearServerApi();
};

int nearEncodeEmotInfo(const NearEmotInfo *info, paf::string *outBase64);
int nearDecodeEmotInfo(NearEmotInfo *outInfo, const paf::string &base64);

#endif /* VSH_APP_NEAR_SERVER_API_H */
