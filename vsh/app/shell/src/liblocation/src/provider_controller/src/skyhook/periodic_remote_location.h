#ifndef SKYHOOK_PERIODIC_REMOTE_LOCATION_H
#define SKYHOOK_PERIODIC_REMOTE_LOCATION_H

#include "measurement_cache.h"
#include "rest_requests.h"

#include <algorithm>
#include <map>
#include <memory>

namespace WPS {

struct PendingScanLess {
	/* 0x8104d264 */
	__attribute__((noinline)) bool apVectorLess(
		const std::vector<AP> &a, const std::vector<AP> &b) const
	{
		return std::lexicographical_compare(
			a.begin(), a.end(), b.begin(), b.end(), APMacLess());
	}

	/* 0x8104d30c */
	bool operator()(const ScanData &a, const ScanData &b) const
	{
		if (apVectorLess(a.aps, b.aps))
			return true;
		if (apVectorLess(b.aps, a.aps))
			return false;
		return std::lexicographical_compare(
			a.cells.begin(), a.cells.end(),
			b.cells.begin(), b.cells.end(), CellIdLess());
	}
};

/* size 0x6c */
class PeriodicRemoteLocation {
public:
	/* 0x81019964 */
	explicit PeriodicRemoteLocation(LocationDeterminationRemote *remote);
	~PeriodicRemoteLocation()
	{
		abortPendingRequests();
		delete _mutex;
	}

	/* 0x810199c2 */
	void clearUnauthorizedTimer();
	/* 0x810199fa */
	void discardScheduledRequest();
	/* 0x81019a3e */
	void abortPendingRequests();
	/* 0x81019dca */
	std::auto_ptr<LocationResult> determineLocation(const ScanData &scan,
		int iteration, size_t scansCompleted);
	/* 0x81019f80 */
	void startScheduledRequest(const Auth &auth, StreetAddressLookup lookup);
	/* 0x8101a1be */
	size_t getCompletedRequestsCount() const;
	/* 0x8101a1da */
	size_t getCompletedScansCount() const;

private:
	typedef std::map<ScanData, HttpRequest *, PendingScanLess> PendingRequestMap;

	/* size 0x70 */
	struct ScheduledRequest {
		ScanData scan;
		int iteration;
		size_t scansCompleted;

		ScheduledRequest(const ScanData &s, int iter, size_t completed)
			: scan(s)
			, iteration(iter)
			, scansCompleted(completed)
		{
		}
	};

	/* size 0x14 */
	struct CallbackContext {
		PeriodicRemoteLocation *self;
		PendingRequestMap::iterator entry;
		unsigned long startTime;
		int iteration;
		size_t scansCompleted;

		/* 0x8104d694 */
		CallbackContext(PeriodicRemoteLocation *owner,
			PendingRequestMap::iterator it, int iter, size_t completed)
			: self(owner)
			, entry(it)
			, startTime(SPI::getTickCountMs())
			, iteration(iter)
			, scansCompleted(completed)
		{
		}
	};

	/* 0x81019abe */
	void saveResult(std::auto_ptr<LocationResult> result);
	/* 0x81019b80 */
	bool hasChanceForBetterLocation(const ScanData &scan,
		const LocationResult &cachedResult) const;
	/* 0x81019cc8 */
	std::auto_ptr<LocationResult> searchCache(const ScanData &scan, int iteration);
	/* 0x81019f58 */
	bool isUnauthorizedTimerActive(const unsigned long &now) const;
	/* 0x8101a1f6 */
	void setUnauthorizedTimer(const unsigned long &requestStartTime);
	/* 0x8101a22a */
	void handleRemoteResponse(int errorCode, const WPS_Location *cLoc,
		const CallbackContext *ctx);
	/* 0x8101a404 */
	static int remoteCallback(void *arg, int errorCode,
		const WPS_Location *cLoc, const WPS_IPLocation *ipLoc);

	Logger _logger;
	SPI::Mutex *_mutex;
	LocationDeterminationRemote *_remote;
	MeasurementCache _cache;
	PendingRequestMap _pendingRequests;
	size_t _requestsCompleted;
	size_t _scansCompletedFromResponses;
	size_t _scansCompleted;
	unsigned long _unauthorizedTime;
	unsigned long _unauthorizedClearedTime;
	std::auto_ptr<LocationResult> _savedResult;
	std::auto_ptr<ScheduledRequest> _scheduledRequest;
};

} /* namespace WPS */

#endif /* SKYHOOK_PERIODIC_REMOTE_LOCATION_H */
