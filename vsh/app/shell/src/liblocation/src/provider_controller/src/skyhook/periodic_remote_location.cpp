#include "periodic_remote_location.h"

namespace WPS {

/* 0x8108641c */
unsigned long kInvalidTimestamp = static_cast<unsigned long>(-1);

namespace {

const unsigned long kUnauthorizedDurationMs = 3600000;

} /* namespace */

/* 0x81019964 */
PeriodicRemoteLocation::PeriodicRemoteLocation(LocationDeterminationRemote *remote)
	: _logger("WPS.API.PeriodicRemoteLocation")
	, _mutex(SPI::Mutex::newInstance())
	, _remote(remote)
	, _cache(Config::instance->remoteCacheMaxSize)
	, _pendingRequests()
	, _requestsCompleted(0)
	, _scansCompletedFromResponses(0)
	, _scansCompleted(0)
	, _unauthorizedTime(kInvalidTimestamp)
	, _unauthorizedClearedTime(SPI::getTickCountMs())
	, _savedResult()
	, _scheduledRequest()
{
}

/* 0x810199c2 */
void PeriodicRemoteLocation::clearUnauthorizedTimer()
{
	SPI::MutexLock lock(_mutex);
	_logger.debug("clearing unauthorized timer");
	_unauthorizedTime = kInvalidTimestamp;
	_unauthorizedClearedTime = SPI::getTickCountMs();
}

/* 0x810199fa */
void PeriodicRemoteLocation::discardScheduledRequest()
{
	SPI::MutexLock lock(_mutex);
	if (_scheduledRequest.get() != 0) {
		_logger.debug("discarding scheduled remote request");
		if (_scansCompleted < _scheduledRequest->scansCompleted)
			_scansCompleted = _scheduledRequest->scansCompleted;
		_scheduledRequest.reset(0);
	}
}

/* 0x81019a3e */
void PeriodicRemoteLocation::abortPendingRequests()
{
	_logger.debug("aborting pending requests");
	SPI::MutexLock lock(_mutex);
	while (!_pendingRequests.empty()) {
		HttpRequest *req = _pendingRequests.begin()->second;
		req->addRef();
		_mutex->unlock();
		req->abort();
		_mutex->lock();
		req->release();
	}
	discardScheduledRequest();
}

/* 0x81019abe */
void PeriodicRemoteLocation::saveResult(std::auto_ptr<LocationResult> result)
{
	if (_savedResult.get() != 0 && _savedResult->returnCode == 0) {
		if (result->returnCode != 0) {
			_logger.debug("keeping previous remote location because new one is null");
		} else {
			LocationQuality newQual = {
				result->location.nap > 0,
				result->location.timestamp
			};
			LocationQuality oldQual = {
				_savedResult->location.nap > 0,
				_savedResult->location.timestamp
			};
			if (isBetterLocation(newQual, oldQual)) {
				_logger.debug("saving new remote location because it is better");
				_savedResult = result;
			} else {
				_logger.debug("keeping previous remote location because it is better");
			}
		}
	} else {
		_logger.debug("saving new remote result because no previous one");
		_savedResult = result;
	}
}

/* 0x81019b80 */
bool PeriodicRemoteLocation::hasChanceForBetterLocation(const ScanData &scan,
	const LocationResult &cachedResult) const
{
	if (cachedResult.returnCode == 99) {
		_logger.debug("no entry exists in the cache, chance to get a better location");
		return true;
	}
	if (cachedResult.returnCode != 0) {
		_logger.debug("entry from cache is a no-location, no chance to get a better location");
		return false;
	}
	if (cachedResult.location.nap < 3 && !apSetSubset(scan.aps, cachedResult.scanData.aps)) {
		_logger.debug("cached location is poor nap and we got some new aps not in cache");
		return true;
	}
	if (static_cast<float>(Config::instance->fuzzyAPMatchFallbackProbability) > 0.0f) {
		float matchRatio = apSetJaccardSimilarity(scan.aps, cachedResult.scanData.aps);
		if (matchRatio > 0.0f && matchRatio < 0.8f) {
			_logger.debug("cached location has few scanned aps (%.2f match)", matchRatio);
			return true;
		}
	}
	if (cachedResult.location.ncell == 0 && !cellSetSubset(scan.cells, cachedResult.scanData.cells)) {
		_logger.debug("cached location is not cell-based and we got some new cells not in cache");
		return true;
	}
	_logger.debug("entry was found in the remote cache, no chance to get a better remote location");
	return false;
}

/* 0x81019cc8 */
std::auto_ptr<LocationResult> PeriodicRemoteLocation::searchCache(
	const ScanData &scan, int iteration)
{
	ScanData matchedScan;
	Location loc;
	int code = _cache.search(scan, matchedScan, loc);
	if (_logger.isDebugEnabled()) {
		_logger.debug("cache search result: %d, %s",
			code, loc.toString(0).c_str());
	}
	std::vector<MAC> emptyBlackList;
	return createLocationResult(code, matchedScan, loc, iteration, emptyBlackList);
}

/* 0x81019dca */
std::auto_ptr<LocationResult> PeriodicRemoteLocation::determineLocation(
	const ScanData &scan, int iteration, size_t scansCompleted)
{
	SPI::MutexLock lock(_mutex);
	_logger.debug("trying to determine location remotely (iteration %d, %zu scans completed)",
		iteration, scansCompleted);

	std::auto_ptr<LocationResult> cached = searchCache(scan, iteration);
	if (scan.wifiScanCompleted
		&& hasChanceForBetterLocation(scan, *cached)
		&& _cache.shouldSendRemoteRequest(scan)) {
		_logger.debug("scheduling remote request since a wifi scan completed");
		_scheduledRequest.reset(new ScheduledRequest(scan, iteration, scansCompleted));
	} else {
		_logger.debug("not scheduling remote request");
		_scansCompleted = scansCompleted;
	}

	if (cached->returnCode == 0) {
		_logger.debug("trying to save cached remote");
		saveResult(cached);
	}

	_scansCompleted = std::max(_scansCompleted, _scansCompletedFromResponses);
	_logger.debug("%zu scans completed", _scansCompleted);

	if (_savedResult.get() != 0)
		return _savedResult;

	return createErrorLocationResult(6, scan, iteration);
}

/* 0x81019f58 */
bool PeriodicRemoteLocation::isUnauthorizedTimerActive(const unsigned long &now) const
{
	if (_unauthorizedTime == kInvalidTimestamp)
		return false;
	return (now - _unauthorizedTime) < kUnauthorizedDurationMs;
}

/* 0x81019f80 */
void PeriodicRemoteLocation::startScheduledRequest(const Auth &auth,
	StreetAddressLookup lookup)
{
	SPI::MutexLock lock(_mutex);
	std::auto_ptr<ScheduledRequest> scheduled(_scheduledRequest);
	if (scheduled.get() == 0)
		return;

	_logger.debug("trying to start a remote request...");
	unsigned long now = SPI::getTickCountMs();
	if (isUnauthorizedTimerActive(now)) {
		_logger.debug("not starting a new request because we previously received a response of unauthorized");
		return;
	}
	if (!RESTClient::isServerConfigured()) {
		_logger.debug("can't determine location remotely because network mode is not enabled");
		return;
	}
	if (!scheduled->scan.hasApOrCell()) {
		_logger.debug("not starting a new request because there are no APs/cells");
		return;
	}
	if (_pendingRequests.size() >= static_cast<size_t>(Config::instance->maxRemotePending)) {
		_logger.debug("not starting a new request because there are too many pending: %zu",
			_pendingRequests.size());
		return;
	}

	std::pair<PendingRequestMap::iterator, bool> inserted =
		_pendingRequests.insert(std::make_pair(scheduled->scan, static_cast<HttpRequest *>(0)));
	if (!inserted.second) {
		_logger.debug("not starting a new request because there is an outstanding one with the same set of APs/cells");
		return;
	}

	if (_logger.isDebugEnabled()) {
		_logger.debug("starting a new request. The number of outstanding requests is %zu",
			_pendingRequests.size());
	}

	CallbackContext *ctx = new CallbackContext(this, inserted.first,
		scheduled->iteration, scheduled->scansCompleted);
	HttpRequest *req = _remote->sendLocationRQ(auth, lookup, scheduled->scan,
		&PeriodicRemoteLocation::remoteCallback, ctx);

	PendingRequestMap::iterator it = _pendingRequests.find(scheduled->scan);
	if (it == _pendingRequests.end()) {
		_logger.debug("remote location callback was invoked immediately");
		req->release();
	} else {
		_logger.debug("the remote location request has been started successfully");
		it->second = req;
	}
}

/* 0x8101a1be */
size_t PeriodicRemoteLocation::getCompletedRequestsCount() const
{
	SPI::MutexLock lock(_mutex);
	return _requestsCompleted;
}

/* 0x8101a1da */
size_t PeriodicRemoteLocation::getCompletedScansCount() const
{
	SPI::MutexLock lock(_mutex);
	return _scansCompleted;
}

/* 0x8101a1f6 */
void PeriodicRemoteLocation::setUnauthorizedTimer(const unsigned long &requestStartTime)
{
	if (static_cast<long>(_unauthorizedClearedTime - requestStartTime) >= 0) {
		_logger.debug("not setting unauthorized timer because it was cleared since request started");
	} else {
		_logger.debug("setting unauthorized timer");
		_unauthorizedTime = requestStartTime;
	}
}

/* 0x8101a22a */
void PeriodicRemoteLocation::handleRemoteResponse(int errorCode,
	const WPS_Location *cLoc, const CallbackContext *ctx)
{
	if (_logger.isDebugEnabled()) {
		_logger.debug("remote async response received: code=%d age=%lu iteration=%d scansCompleted=%zu",
			errorCode, SPI::getTickCountMs() - ctx->startTime,
			ctx->iteration, ctx->scansCompleted);
	}

	SPI::MutexLock lock(_mutex);
	++_requestsCompleted;
	_scansCompletedFromResponses = std::max(_scansCompletedFromResponses, ctx->scansCompleted);
	_logger.debug("%zu requests completed, %zu scans completed",
		_requestsCompleted, _scansCompletedFromResponses);

	if (errorCode == 4) {
		_logger.debug("saving that we are unauthorized");
		setUnauthorizedTimer(ctx->startTime);
	}

	const ScanData &scan = ctx->entry->first;
	Location loc;
	if (cLoc != 0) {
		loc = Location::fromC(*cLoc);
		updateLocationTimestamp(loc, scan);
		if (_logger.isDebugEnabled()) {
			_logger.debug("remote async response location received: %s",
				loc.toString(0).c_str());
		}
	}

	_cache.add(scan, errorCode, loc);
	std::vector<MAC> emptyBlackList;
	std::auto_ptr<LocationResult> result = createLocationResult(
		errorCode, ctx->entry->first, loc, ctx->iteration, emptyBlackList);

	ctx->entry->second->release();
	_pendingRequests.erase(ctx->entry);
	saveResult(result);
}

/* 0x8101a404 */
int PeriodicRemoteLocation::remoteCallback(void *arg, int errorCode,
	const WPS_Location *cLoc, const WPS_IPLocation *)
{
	CallbackContext *ctx = static_cast<CallbackContext *>(arg);
	ctx->self->handleRemoteResponse(errorCode, cLoc, ctx);
	delete ctx;
	return 1;
}

} /* namespace WPS */
