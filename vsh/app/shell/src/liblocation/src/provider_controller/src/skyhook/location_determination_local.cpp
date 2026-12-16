#include "location_determination_local.h"

#include <map>
#include <set>

namespace WPS {

/* 0x810152ec */
LocationDeterminationLocal::LocationDeterminationLocal(PowerPolicy *powerPolicy)
	: _logger("WPS.API.LocationDeterminationLocal")
	, _mutex(SPI::Mutex::newInstance())
	, _auth(0)
	, _localFilePaths()
	, _extraFilePaths()
	, _localFiles(0)
	, _extraFiles(0)
	, _xpsAlgorithm(0)
	, _cellAlgorithm(0)
	, _tilingConfig()
	, _tiling(0)
	, _scanCache(0)
	, _powerPolicy(powerPolicy)
{
}

/* 0x81015342 */
int LocationDeterminationLocal::setTilingConfig(const TilingConfig &config)
{
	SPI::MutexLock lock(_mutex.get());
	if (_tilingConfig != config)
		_tiling.reset(0);
	_tilingConfig = config;
	return 0;
}

/* 0x81015390 */
int LocationDeterminationLocal::setScanCache(ScanCache *scanCache)
{
	SPI::MutexLock lock(_mutex.get());
	if (_scanCache != scanCache)
		_tiling.reset(0);
	_scanCache = scanCache;
	return 0;
}

/* 0x810153c4 */
int LocationDeterminationLocal::init(const Auth &auth)
{
	SPI::MutexLock lock(_mutex.get());

	if (_xpsAlgorithm.get() == 0)
		_xpsAlgorithm.reset(new XPSSwitchingAlgorithm(_powerPolicy));

	if (_cellAlgorithm.get() == 0)
		_cellAlgorithm.reset(new CellPositioning());

	if (_auth != auth) {
		_auth = auth;
		_localFiles.reset(0);
		_tiling.reset(0);
	}

	if (!_localFilePaths.empty() && _localFiles.get() == 0) {
		_logger.info("opening %zu local files", _localFilePaths.size());
		_localFiles.reset(new PositioningFileCollection(auth, Config::instance->maxOpenedFiles));
		_localFiles->addFiles(_localFilePaths);
	}

	if (_tiling.get() == 0) {
		if (!auth.username.empty() && !auth.realm.empty()) {
			if (RESTClient::isServerConfigured()) {
				if (_logger.isInfoEnabled()) {
					_logger.info("tiling is configured for: %zu/%zu %s",
						_tilingConfig.maxSessionSize,
						_tilingConfig.maxTotalSize,
						_tilingConfig.dir.c_str());
				}
				_tiling.reset(new Tiling(auth, _scanCache, _tilingConfig));
			} else {
				_logger.info("tiling is disabled (no network)");
			}
		} else {
			_logger.info("tiling is disabled (no authentication)");
		}
	}

	return 0;
}

/* 0x8101557e */
int LocationDeterminationLocal::stop()
{
	return 0;
}

/* 0x81015582 */
void LocationDeterminationLocal::lookupData(const ScanData &scan,
	APResults &apResults, std::vector<CellLocation> &cellLocations,
	bool cellOnly, bool allowNetworkRequests)
{
	if (!scan.hasApOrCell())
		return;

	if (_tiling.get() != 0)
		_tiling->get(scan, apResults, cellLocations, cellOnly, allowNetworkRequests);

	std::vector<PositioningFile *> brokenFiles;
	if (_localFiles.get() != 0) {
		if (cellOnly) {
			if (cellLocations.empty())
				_localFiles->findCells(scan.cells, cellLocations, brokenFiles);
		} else {
			int typeMask = apResults.normalAPs.empty()
				? (AP_TYPE_NORMAL | AP_TYPE_VENUE)
				: AP_TYPE_VENUE;
			APResults localResults;
			_localFiles->findAPs(scan.aps, localResults, brokenFiles, true,
				buildApTypeSet(typeMask));
			apResults.mergeMissing(localResults);
		}
	}
}

/* 0x81015656 */
bool LocationDeterminationLocal::isConfigured() const
{
	return _localFiles.get() != 0 || _tiling.get() != 0;
}

/* 0x81015668 */
int LocationDeterminationLocal::determineLocation(const ScanData &scan,
	bool cellOnly, bool trackingMode, Location &outLocation,
	std::vector<MAC> *outKnownMacs)
{
	SPI::MutexLock lock(_mutex.get());
	unsigned long now = SPI::getTickCountMs();
	APResults apResults;
	std::vector<CellLocation> cellLocations;

	if (isConfigured()) {
		bool allowNet = (_powerPolicy != 0) ? _powerPolicy->allowNetworkRequests(now) : true;
		lookupData(scan, apResults, cellLocations, cellOnly, allowNet);
	} else {
		_logger.info("tiling and local file paths not configured, locally determined wifi/cell fix will not be available");
	}

	if (_logger.isDebugEnabled()) {
		_logger.debug("scanned %zu APs (%s): %s",
			scan.aps.size(),
			scan.wifiScanCompleted ? "new" : "cached",
			joinToString(scan.aps).c_str());
		_logger.debug("scanned %zu cells: %s",
			scan.cells.size(),
			joinToString(scan.cells).c_str());
		if (scan.gpsData.fix.get() != 0) {
			_logger.debug("GPS location: %s (%s)",
				scan.gpsData.fix->toString().c_str(),
				SPI::timestampToString(scan.gpsData.fix->tickMs).c_str());
		}
		_logger.debug("located %zu APs", apResults.normalAPs.size());
		_logger.debug("located %zu user APs", apResults.staticAPs.size());
		_logger.debug("located %zu venues", apResults.venueAPs.size());
		for (std::map<int32_t, std::vector<APLocation> >::const_iterator it = apResults.venueAPs.begin();
		     it != apResults.venueAPs.end(); ++it) {
			_logger.debug("%zu APs in venue %u", it->second.size(),
				static_cast<unsigned int>(it->first));
		}
		_logger.debug("located %zu cells", cellLocations.size());
	}

	LocationAlgorithm *algo = cellOnly ? _cellAlgorithm.get() : _xpsAlgorithm.get();
	int ret = algo->determineLocation(scan.aps, apResults, scan.cells, cellLocations,
		scan.gpsData, scan.accelSamples, trackingMode, now, outLocation);

	if (ret == 0 && outKnownMacs != 0) {
		for (std::vector<APLocation>::const_iterator it = apResults.normalAPs.begin();
		     it != apResults.normalAPs.end(); ++it) {
			outKnownMacs->push_back(it->mac);
		}
	}

	if (ret == 3 && !scan.cells.empty())
		return 6;
	return ret;
}

/* 0x8101595e */
void LocationDeterminationLocal::injectLocation(const Location &loc)
{
	SPI::MutexLock lock(_mutex.get());
	if (_xpsAlgorithm.get() != 0)
		_xpsAlgorithm->injectLocation(loc);
	if (_cellAlgorithm.get() != 0)
		_cellAlgorithm->injectLocation(loc);
}

/* 0x81015990 */
void LocationDeterminationLocal::scheduleTilingResume()
{
	SPI::MutexLock lock(_mutex.get());
	if (_tiling.get() != 0)
		_tiling->scheduleResume();
}

/* 0x810159b2 */
bool LocationDeterminationLocal::isTilingBusy()
{
	SPI::MutexLock lock(_mutex.get());
	return _tiling.get() != 0 && _tiling->isBusy();
}

/* 0x810159e0 */
void LocationDeterminationLocal::abortTiling()
{
	SPI::MutexLock lock(_mutex.get());
	if (_tiling.get() != 0)
		_tiling->abort();
}

/* 0x81015a02 */
void LocationDeterminationLocal::postTilingRQ()
{
	SPI::MutexLock lock(_mutex.get());
	if (_tiling.get() != 0)
		_tiling->postTilingRQ();
}

/* 0x81015a26 */
void LocationDeterminationLocal::setPowerStatus(SPI::PowerStatus::State state)
{
	SPI::MutexLock lock(_mutex.get());
	if (_tiling.get() != 0)
		_tiling->setPowerStatus(state);
}

/* 0x81015a4c */
void LocationDeterminationLocal::setWifiConnected(bool connected)
{
	SPI::MutexLock lock(_mutex.get());
	if (_tiling.get() != 0)
		_tiling->setWifiConnected(connected);
}

/* 0x81015a74 */
void LocationDeterminationLocal::resetDisabledTiling()
{
	SPI::MutexLock lock(_mutex.get());
	if (_tiling.get() != 0 && _tiling->isDisabled()) {
		_logger.debug("reset tiling that has become disabled");
		_tiling.reset(0);
	}
}

} /* namespace WPS */
