#include "tiling.h"

#include <algorithm>
#include <map>
#include <set>

namespace WPS {

namespace {

struct TileCountLess {
	bool operator()(const std::pair<const TileId, size_t> &a,
		const std::pair<const TileId, size_t> &b) const
	{
		return a.second < b.second;
	}
};

struct APLocationMacLess {
	/* 0x8104ef9c */
	__attribute__((noinline)) bool operator()(const APLocation &a, const APLocation &b) const
	{
		return a.mac.compare(b.mac) < 0;
	}
};

} /* namespace */
} /* namespace WPS */

namespace std {
template <>
inline __attribute__((noinline))
vector<WPS::APLocation>::~vector() _NOEXCEPT
{
	if (this->_Myfirst != 0) {
		this->_Getal().deallocate(this->_Myfirst, this->_Myend - this->_Myfirst);
		this->_Myfirst = 0;
		this->_Mylast = 0;
		this->_Myend = 0;
	}
}
template <>
inline __attribute__((always_inline)) void
_Chunked_merge<WPS::APLocation *, WPS::APLocation *, int, WPS::APLocationMacLess>(
	WPS::APLocation *first, WPS::APLocation *last, WPS::APLocation *dest,
	int chunk, int count, WPS::APLocationMacLess pred)
{
	for (int pairChunk = chunk * 2; pairChunk <= count; count -= pairChunk) {
		WPS::APLocation *mid1 = first + chunk;
		WPS::APLocation *mid2 = mid1 + chunk;
		dest = _Merge(first, mid1, mid1, mid2, dest, pred);
		first = mid2;
	}
	if (count <= chunk)
		_Move(first, last, dest);
	else {
		WPS::APLocation *mid1 = first + chunk;
		_Merge(first, mid1, mid1, last, dest, pred);
	}
}
} /* namespace std */

namespace WPS {
namespace {

struct APLocationMacEqual {
	bool operator()(const APLocation &a, const APLocation &b) const
	{
		return a.mac == b.mac;
	}
};

/* 0x8104f6d0 */
__attribute__((noinline)) void sortAndUniqueAPs(std::vector<APLocation> &vec,
	APLocationMacEqual eq, APLocationMacLess less)
{
	std::stable_sort(vec.begin(), vec.end(), less);
	vec.erase(std::unique(vec.begin(), vec.end(), eq), vec.end());
}

struct TileDescriptorVersionDesc {
	bool operator()(const TileDescriptor &a, const TileDescriptor &b) const
	{
		return a.tileId.version > b.tileId.version;
	}
};

} /* namespace */

/* 0x81051bd4 */
bool compareTileDescriptorBySize(const TileDescriptor &a, const TileDescriptor &b)
{
	return a.size < b.size;
}

/* 0x8101a424 */
TileCollection &Tiling::collectionForTile(const TileId &tile)
{
	if (tile.isGsm)
		return _cellTiles;
	if (tile.isUser)
		return _userApTiles;
	return _apTiles;
}

/* 0x8101a444 */
void Tiling::splitExtension(const std::string &filename, std::string &base, std::string &ext)
{
	size_t dotPos = filename.find_last_of('.');
	base = filename.substr(0, dotPos);
	if (dotPos != std::string::npos)
		ext = filename.substr(dotPos + 1);
}

/* 0x8101a4fe */
void Tiling::splitString(const std::string &str, char delim, std::list<std::string> &out)
{
	size_t start = 0;
	for (;;) {
		size_t pos = str.find(delim, start);
		if (pos == std::string::npos) {
			out.push_back(str.substr(start));
			break;
		}
		out.push_back(str.substr(start, pos - start));
		start = pos + 1;
	}
}

/* 0x8101a5ae */
bool Tiling::loadExistingTiles(bool isCell, bool isUser)
{
	std::string dirPath = isCell ? _cellDir : _dir;
	if (dirPath.empty())
		return false;

	std::auto_ptr<SPI::Directory> dir(SPI::Directory::newInstance());
	int err = dir->open(dirPath);
	if (err != 0) {
		_logger.error("failed to open %s with error %d", dirPath.c_str(), err);
		return false;
	}

	_logger.debug("looking for existing tiles in %s...", dirPath.c_str());

	std::list<std::string> files;
	err = dir->list(files);
	if (err != 0) {
		_logger.error("failed to enumerate files in %s, error code %d", dirPath.c_str(), err);
		return false;
	}

	std::auto_ptr<SPI::File> file(SPI::File::newInstance());
	std::list<TileDescriptor> foundTiles;

	for (std::list<std::string>::iterator it = files.begin(); it != files.end(); ++it) {
		const std::string &name = *it;
		_logger.debug("considering file %s", name.c_str());

		std::string base;
		std::string ext;
		splitExtension(name, base, ext);
		if (ext != "dat")
			continue;

		std::list<std::string> parts;
		splitString(base, '_', parts);
		if (isUser) {
			if (parts.front() != "user")
				continue;
			parts.pop_front();
		}
		if (parts.size() != 2)
			continue;

		std::string tileId = parts.front();
		std::string verStr = parts.back();
		if (tileId.empty() || verStr.empty())
			continue;

		std::string fullPath = dirPath + name;
		if (!file->isFile(fullPath)) {
			_logger.warn("tile %s is not a file?!", fullPath.c_str());
			continue;
		}

		int fileSize = file->size(fullPath);
		if (fileSize == -1) {
			_logger.warn("couldn't get size of tile %s", fullPath.c_str());
			continue;
		}

		_logger.debug("found tile %s", name.c_str());
		unsigned long ver = SPI::strtoul(verStr);
		TileDescriptor desc(tileId, ver, static_cast<unsigned long>(fileSize),
			isCell, isUser, fullPath);
		foundTiles.push_back(desc);
	}

	foundTiles.sort(TileDescriptorVersionDesc());

	int index = 0;
	for (std::list<TileDescriptor>::iterator it = foundTiles.begin();
		it != foundTiles.end(); ++it, ++index) {
		collectionForTile(*it).addTile(index, *it);
	}

	return true;
}

/* 0x8101a9cc */
std::pair<bool, bool> Tiling::loadAllExistingTiles()
{
	bool apOk = false;
	bool cellOk = false;
	if (loadExistingTiles(false, true))
		apOk = loadExistingTiles(false, false);
	if (Config::instance->cellTileSizeRatio != 0.0) {
		if (loadExistingTiles(true, false))
			cellOk = true;
	}
	return std::make_pair(apOk, cellOk);
}

/* 0x8101aa2a */
unsigned long Tiling::computeTileQuota(unsigned long totalQuota, bool isCell)
{
	double ratio = Config::instance->cellTileSizeRatio;
	if (!isCell)
		ratio = 1.0 - ratio;
	return static_cast<unsigned long>(ratio * static_cast<double>(totalQuota));
}

/* 0x8101aa5a */
Tiling::Tiling(const Auth &auth, ScanCache *scanCache, const TilingConfig &config)
	: _logger("WPS.API.Tiling")
	, _dir(config.dir)
	, _userDir(_dir + "user_")
	, _cellDir(_dir + "cell/")
	, _callback(config.callback)
	, _callbackArg(config.callbackArg)
	, _mutex(SPI::Mutex::newInstance())
	, _client(0)
	, _tilingRQInProgress(false)
	, _apDownloadInProgress(false)
	, _cellDownloadInProgress(false)
	, _disabled(false)
	, _apDownloadDisabled(false)
	, _cellDownloadDisabled(false)
	, _tilingRQPending(false)
	, _pendingIncludeAp(false)
	, _pendingIncludeCell(false)
	, _newTileListReceived(false)
	, _resumeScheduled(false)
	, _deepSearchDoneEvent(SPI::Event::newInstance())
	, _scanCache(scanCache)
	, _nullApCache(604800000, "WPS.API.NullApTileCache", 60)
	, _nullCellCache(604800000, "WPS.API.NullCellTileCache", 60)
	, _apTiles(auth, computeTileQuota(config.maxTotalSize, false),
		static_cast<size_t>(Config::instance->maxOpenedFiles - 1),
		static_cast<size_t>(-1))
	, _userApTiles(auth, _apTiles.maxTotalSize(), 1, 1)
	, _cellTiles(auth, computeTileQuota(config.maxTotalSize, true),
		static_cast<size_t>(Config::instance->maxOpenedFiles),
		static_cast<size_t>(-1))
	, _mainTileSet(4)
	, _movedOutOfMainTile(false)
	, _apDownloadQueue()
	, _cellDownloadQueue()
	, _apDownloadTotal(0)
	, _cellDownloadTotal(0)
	, _inDownloadCall(false)
	, _downloadFailedDuringCall(false)
	, _downloadFile(0)
	, _downloadFilePath()
	, _lastTilingRQTime(SPI::getTickCountMs())
	, _periodicPowerWifiTime(kInvalidTimestamp)
	, _periodicPowerWifiBgTime(kInvalidTimestamp)
	, _onExternalPower(false)
	, _onWifi(false)
	, _tunedScanData()
	, _tunedTilingRQCount(0)
	, _tunedDownloadCount(0)
	, _tunedWriteFailures(0)
	, _tilingRQCount(0)
	, _downloadCount(0)
{
	_deepSearchDoneEvent->signal();
	_userApTiles.setListener(this);

	std::pair<bool, bool> loaded = loadAllExistingTiles();
	unsigned long apSessionQuota = computeTileQuota(
		loaded.first ? config.maxSessionSize : 0, false);
	unsigned long cellSessionQuota = computeTileQuota(
		loaded.second ? config.maxSessionSize : 0, true);

	_apDownloadDisabled = (apSessionQuota == 0);
	_cellDownloadDisabled = (cellSessionQuota == 0);
	_logger.debug("tiling is %s for ap, %s for cell",
		_apDownloadDisabled ? "disabled" : "enabled",
		_cellDownloadDisabled ? "disabled" : "enabled");

	_client.reset(new TilingClient(auth,
		static_cast<int>(apSessionQuota),
		static_cast<int>(cellSessionQuota),
		this));
}

/* 0x8101ad14 */
void Tiling::abort()
{
	_client->abort();
}

/* 0x8101ad1e */
void Tiling::scheduleTilingRQ(bool includeAp, bool includeCell)
{
	_tilingRQPending = true;
	if (_logger.isDebugEnabled()) {
		_logger.debug("scheduling TilingRQ (ap tiles %s, cell tiles %s)",
			includeAp ? "on" : "off",
			includeCell ? "on" : "off");
	}
	_pendingIncludeAp = _pendingIncludeAp || includeAp;
	_pendingIncludeCell = _pendingIncludeCell || includeCell;
}

/* 0x8101ad88 */
bool Tiling::isPeriodicPowerWifiDue(unsigned long *timer, unsigned long period)
{
	return _onExternalPower
		&& _onWifi
		&& !_apDownloadDisabled
		&& (*timer == kInvalidTimestamp || SPI::getTickCountMs() - *timer >= period);
}

/* 0x8101adc8 */
bool Tiling::isTilingRQInProgress()
{
	if (!_tilingRQInProgress)
		return false;
	_logger.debug("another tiling session is already in progress");
	return true;
}

/* 0x8101ade6 */
uint16_t Tiling::interleaveBits(uint8_t x, uint8_t y)
{
	uint32_t result = 0;
	int shift = 0;
	uint32_t mask = 3;
	do {
		result |= ((mask & x) << shift) | ((mask & y) << (shift + 2));
		shift += 2;
		mask <<= 2;
	} while (shift < 8);
	return static_cast<uint16_t>(result);
}

/* 0x8101ae12 */
std::string Tiling::computeTileId(double lat, double lon)
{
	double shiftedLon = lon + 180.0;
	double shiftedLat = lat + 90.0;
	uint16_t high = static_cast<uint16_t>(
		static_cast<int>(shiftedLon) + 360 * static_cast<int>(shiftedLat));
	uint8_t fracLon = static_cast<uint8_t>(
		clampDouble((shiftedLon - static_cast<double>(static_cast<int>(shiftedLon))) * 256.0,
			0.0, 255.0));
	uint8_t fracLat = static_cast<uint8_t>(
		clampDouble((shiftedLat - static_cast<double>(static_cast<int>(shiftedLat))) * 256.0,
			0.0, 255.0));
	uint16_t low = interleaveBits(fracLon, fracLat);

	char buf[9];
	SPI::snprintf(buf, sizeof(buf), "%04hX%04hX", high, low);
	buf[8] = '\0';
	return std::string(buf);
}

/* 0x8104e6d4 */
__attribute__((noinline)) std::map<TileId, size_t>::iterator
findMaxTileCount(std::map<TileId, size_t> &tileCounts, TileCountLess pred)
{
	return std::max_element(tileCounts.begin(), tileCounts.end(), pred);
}

/* 0x8101af2e */
std::pair<bool, TileId> Tiling::findApTiles(const std::vector<AP> &aps,
	APResults &outResults, bool openOnly)
{
	std::set<int> userTypes;
	userTypes.insert(2);
	const TileDescriptor *userTile = _userApTiles.findAPs(aps, outResults, openOnly, userTypes);

	std::set<int> mainTypes;
	mainTypes.insert(5);
	const TileDescriptor *apTile = _apTiles.findAPs(aps, outResults, openOnly, mainTypes);

	if (_logger.isDebugEnabled()) {
		_logger.debug("most aps were found in AP tile %s and user AP tile %s",
			apTile ? apTile->toString().c_str() : "unknown",
			userTile ? userTile->toString().c_str() : "unknown");
	}

	if (!outResults.venueAPs.empty() || !outResults.staticAPs.empty()) {
		std::vector<APLocation> allAPs;
		for (std::map<int32_t, std::vector<APLocation> >::const_iterator it = outResults.venueAPs.begin();
			it != outResults.venueAPs.end(); ++it) {
			allAPs.insert(allAPs.end(), it->second.begin(), it->second.end());
		}
		allAPs.insert(allAPs.end(), outResults.staticAPs.begin(), outResults.staticAPs.end());
		allAPs.insert(allAPs.end(), outResults.normalAPs.begin(), outResults.normalAPs.end());

		sortAndUniqueAPs(allAPs, APLocationMacEqual(), APLocationMacLess());

		std::map<TileId, size_t> tileCounts;
		for (std::vector<APLocation>::const_iterator it = allAPs.begin();
			it != allAPs.end(); ++it) {
			TileId candidate(computeTileId(it->lat, it->lon), 0, false, true);
			const TileDescriptor *matchDesc = _apTiles.findOverlapping(candidate);
			const TileId *match = matchDesc ? &matchDesc->tileId : 0;
			if (match == 0)
				match = _mainTileSet.findOverlapping(candidate);
			if (match == 0)
				match = &candidate;
			++tileCounts[*match];
		}

		std::map<TileId, size_t>::const_iterator best =
			findMaxTileCount(tileCounts, TileCountLess());
		if (best->first.isUser) {
			if (_logger.isDebugEnabled()) {
				_logger.debug("main AP tile not found, even though user tile %s was found",
					best->first.toString().c_str());
			}
			return std::make_pair(false, TileId());
		}

		if (_logger.isDebugEnabled()) {
			_logger.debug("main AP tile found: %s, when venue or user APs were also used",
				best->first.toString().c_str());
		}
		return std::make_pair(true, best->first);
	}

	if (apTile != 0) {
		if (_logger.isDebugEnabled()) {
			_logger.debug("main AP tile found: %s, without using venue or user APs",
				apTile->toString().c_str());
		}
		return std::make_pair(true, TileId(*apTile));
	}

	_logger.debug("main AP tile not found, and no venue or user APs to use");
	return std::make_pair(false, TileId());
}

/* 0x8101b2a8 */
bool Tiling::lookupApTiles(const std::vector<AP> &aps, APResults &outResults, bool allowTilingRQ)
{
	if (aps.empty()) {
		_logger.debug("no aps scanned");
		return isTilingRQInProgress();
	}

	if (!_pendingIncludeCell)
		_tilingRQPending = false;

	bool foundMain = false;
	TileId foundTile;
	if (apSetsIntersect(_tunedScanData.aps, aps)) {
		_logger.debug("skipping tile lookup because haven't received tuned data yet");
	} else {
		std::pair<bool, TileId> res = findApTiles(aps, outResults, true);
		foundMain = res.first;
		foundTile.id = res.second.id;
		foundTile.version = res.second.version;
		foundTile.isGsm = res.second.isGsm;
		foundTile.isUser = res.second.isUser;
	}

	if (isTilingRQInProgress())
		return true;

	if (_apDownloadInProgress && (_apDownloadTotal - _apDownloadQueue.size()) < 2) {
		_logger.debug("the main tile hasn't been downloaded yet");
		return true;
	}

	if (!foundMain) {
		_movedOutOfMainTile = true;
		if (allowTilingRQ) {
			scheduleTilingRQ(true, false);
			return true;
		}
	} else {
		_movedOutOfMainTile = false;
		if (_mainTileSet.findOverlapping(foundTile) != 0) {
			_mainTileSet.add(foundTile);
			if (_logger.isDebugEnabled()) {
				_logger.debug("tile found in main tile set: %s",
					_mainTileSet.toString().c_str());
			}

			size_t knownCount = outResults.normalAPs.size();
			if (knownCount != 0
				&& (SPI::getTickCountMs() - _lastTilingRQTime) > 40000) {
				size_t scannedCount = aps.size();
				double ratio = static_cast<double>(knownCount) / static_cast<double>(scannedCount);
				if (ratio < 0.2) {
					if (_logger.isDebugEnabled()) {
						_logger.debug("known APs ratio is less than threshold: %f (%zu/%zu) < %f",
							ratio, knownCount, scannedCount, 0.2);
					}
					_movedOutOfMainTile = true;
					if (allowTilingRQ) {
						scheduleTilingRQ(true, false);
						return true;
					}
				}
			}
		} else {
			if (_logger.isDebugEnabled()) {
				_logger.debug("tile not found in main tile set: %s",
					_mainTileSet.toString().c_str());
			}
			_movedOutOfMainTile = !_mainTileSet.empty();
			if (allowTilingRQ) {
				scheduleTilingRQ(true, false);
				return true;
			}
		}
	}

	if (isPeriodicPowerWifiDue(&_periodicPowerWifiTime,
		static_cast<unsigned long>(Config::instance->extPowerWifiTilingRQPeriod))) {
		_logger.debug("scheduling request because on Wi-Fi and external power");
		scheduleTilingRQ(true, false);
		return true;
	}

	return false;
}

/* 0x8101b5a2 */
bool Tiling::lookupCellTiles(const ScanData &scan, std::vector<CellLocation> &outResults)
{
	if (scan.cells.empty()) {
		_logger.debug("no cells scanned");
		return isTilingRQInProgress();
	}

	if (!_pendingIncludeAp)
		_tilingRQPending = false;

	const TileDescriptor *cellTile = _cellTiles.findCells(scan.cells, outResults);
	if (_logger.isDebugEnabled()) {
		_logger.debug("most cells were found in cell tile %s",
			cellTile ? cellTile->toString().c_str() : "unknown");
	}

	if (isTilingRQInProgress())
		return true;

	if (_cellDownloadInProgress && (_cellDownloadTotal - _cellDownloadQueue.size()) < 2) {
		_logger.debug("the main cell tile hasn't been downloaded yet");
		return true;
	}

	if (cellTile != 0)
		return false;

	_logger.debug("can't determine location from the current cell tiles");
	scheduleTilingRQ(false, true);
	return true;
}

/* 0x8101b6a4 */
bool Tiling::isReady()
{
	return _deepSearchDoneEvent->wait(0) == 0;
}

/* 0x8101b6be */
void Tiling::get(const ScanData &scan, APResults &apResults,
	std::vector<CellLocation> &cellResults, bool cellOnly, bool allowTilingRQ)
{
	if (!scan.hasApOrCell())
		return;

	if (!isReady()) {
		_logger.debug("tiling is not ready (deep search is in progress)");
		return;
	}

	SPI::MutexLock lock(_mutex.get());
	if (_disabled) {
		_logger.debug("tiling disabled when calling get");
		return;
	}

	_scanCache->add(scan);

	bool busy;
	if (cellOnly)
		busy = lookupCellTiles(scan, cellResults);
	else
		busy = lookupApTiles(scan.aps, apResults, allowTilingRQ);

	if (!busy) {
		size_t histSize = estimateHistoryXmlSize(*_scanCache->history());
		if (_logger.isDebugEnabled())
			_logger.debug("scan history size: %zu KB", histSize >> 10);
		if (histSize >= 0xDC00) {
			scheduleTilingRQ(false, false);
		} else if (histSize >= 0x7800 && allowTilingRQ) {
			scheduleTilingRQ(false, false);
		}
	}
}

/* 0x8101b7ce */
void Tiling::scheduleResume()
{
	if (_deepSearchDoneEvent->wait(0) != 0) {
		_logger.debug("not resuming since deep search is in progress");
		return;
	}
	SPI::MutexLock lock(_mutex.get());
	_logger.debug("scheduling to resume tile downloads");
	_resumeScheduled = true;
}

/* 0x8101b81e */
void Tiling::stopDownload(const TileId &tile)
{
	if (tile.isGsm)
		_cellDownloadInProgress = false;
	else
		_apDownloadInProgress = false;
}

/* 0x8101b836 */
void Tiling::abortDownloadFile()
{
	if (_downloadFile.get() != 0) {
		_downloadFile->close();
		_downloadFile->remove(_downloadFilePath);
		_downloadFile.reset(0);
		_downloadFilePath.clear();
	}
}

/* 0x8101b86a */
std::string Tiling::buildTilePath(const TileId &tile)
{
	const std::string &prefix = tile.isGsm ? _cellDir : (tile.isUser ? _userDir : _dir);
	return prefix + tile.toString() + ".dat";
}

/* 0x8101b8ec */
bool Tiling::openDownloadFile(const TileId &tile)
{
	_downloadFile.reset(SPI::File::newInstance());
	_downloadFilePath = buildTilePath(tile);
	if (_downloadFile->open(_downloadFilePath, 0x1101) != 0) {
		_logger.error("failed to create %s", _downloadFilePath.c_str());
		_downloadFile.reset(0);
		_downloadFilePath.clear();
		return false;
	}
	return true;
}

/* 0x8101b99e */
void Tiling::requeueTile(const TileDescriptor &tile, size_t index)
{
	TileGroupList &queue = tile.tileId.isGsm ? _cellDownloadQueue : _apDownloadQueue;
	size_t total = tile.tileId.isGsm ? _cellDownloadTotal : _apDownloadTotal;
	if (total - queue.size() > index) {
		std::list<TileDescriptor> single(1, tile);
		queue.push_front(TileGroup(single));
	} else {
		queue.front().pushFront(tile);
	}
}

/* 0x8101ba22 */
size_t Tiling::totalQueuedForTile(const TileId &tile)
{
	return tile.isGsm ? _cellDownloadTotal : _apDownloadTotal;
}

/* 0x8101ba34 */
std::pair<TileDescriptor *, int> Tiling::popNextDownloadTile()
{
	DownloadQueuePriority apPrio;
	apPrio.inactive = !_apDownloadInProgress;
	apPrio.downloadedCount = _apDownloadTotal - _apDownloadQueue.size();

	DownloadQueuePriority cellPrio;
	cellPrio.inactive = !_cellDownloadInProgress;
	cellPrio.downloadedCount = _cellDownloadTotal - _cellDownloadQueue.size();

	bool pickCell = (apPrio < cellPrio);
	TileGroupList &queue = pickCell ? _cellDownloadQueue : _apDownloadQueue;
	size_t total = pickCell ? _cellDownloadTotal : _apDownloadTotal;
	size_t remaining = queue.size();
	int tileNum = static_cast<int>(total - remaining + 1);

	if (remaining == 0) {
		if (pickCell)
			_cellDownloadInProgress = false;
		else
			_apDownloadInProgress = false;
		return std::make_pair(static_cast<TileDescriptor *>(0), tileNum);
	}

	TileGroup &group = queue.front();
	if (group.tiles.size() != group.initialSize)
		tileNum = -tileNum;

	std::auto_ptr<TileDescriptor> next(group.popNext());
	if (next.get() == 0)
		queue.pop_front();

	return std::make_pair(next.release(), tileNum);
}

/* 0x8101bb4c */
bool Tiling::isDownloading()
{
	return _apDownloadInProgress || _cellDownloadInProgress;
}

/* 0x8101bb60 */
bool Tiling::isUserApTile(const TileId &tile)
{
	return !tile.isGsm && tile.isUser;
}

/* 0x8101bb74 */
const char *Tiling::tileTypeName(const TileId &tile)
{
	if (tile.isGsm)
		return "cell";
	if (tile.isUser)
		return "user ap";
	return "ap";
}

/* 0x8101bb9e */
void Tiling::downloadNextTile()
{
	if (_disabled) {
		_logger.debug("tiling disabled when trying to download next tile");
		return;
	}

	bool debugEnabled = _logger.isDebugEnabled();
	while (isDownloading()) {
		std::pair<TileDescriptor *, int> next = popNextDownloadTile();
		std::auto_ptr<TileDescriptor> tile(next.first);
		bool isFirstInGroup = (next.second >= 0);
		int tileNum = SPI::abs(next.second);
		uint32_t tileIndex = static_cast<uint32_t>(tileNum - 1);

		if (tile.get() == 0) {
			_logger.debug("finished downloading last tile");
			if (_callback != 0) {
				_mutex->unlock();
				_callback(_callbackArg, tileIndex, tileIndex);
				_mutex->lock();
			}
			continue;
		}

		size_t totalTiles = totalQueuedForTile(*tile);
		const TileDescriptor *cached = collectionForTile(*tile).findOverlapping(*tile);
		if (cached != 0) {
			if (debugEnabled) {
				_logger.debug("tile %u intersecting (%s) already in cache (%s)",
					tileIndex, tile->toString().c_str(), cached->toString().c_str());
			}

			if (!_tunedScanData.empty()
				&& _tilingRQCount > _tunedTilingRQCount
				&& tileIndex == 0
				&& isUserApTile(*tile)
				&& cached->tileId.version >= tile->tileId.version
				&& cached->isPrefixOf(*tile)) {
				_logger.debug("cancelling fetch of tuned data because needed user tile is already present");
				_tunedScanData.clear();
			}

			bool shouldDownload = false;
			if (!_tunedScanData.empty() && tileIndex == 0 && isUserApTile(*tile)) {
				_logger.debug("downloading main user tile since a tuning occurred");
				shouldDownload = true;
			} else if (tile->isParentOf(*cached)) {
				_logger.debug("downloading tile since it is larger than existing one");
				shouldDownload = true;
			} else if (static_cast<long>(tile->tileId.version) > static_cast<long>(cached->tileId.version)
				&& tileIndex == 0) {
				_logger.debug("downloading main tile since it is newer than existing one");
				shouldDownload = true;
			} else if (static_cast<long>(tile->tileId.version) > static_cast<long>(cached->tileId.version)
				&& _onWifi && _onExternalPower) {
				_logger.debug("downloading tile since it is newer while on Wi-Fi and external power");
				shouldDownload = true;
			} else if (static_cast<long>(tile->tileId.version - cached->tileId.version) >= 1166400) {
				_logger.debug("downloading tile since it is much newer than existing one");
				shouldDownload = true;
			}

			if (!shouldDownload) {
				_logger.debug("skipping download of tile");
				continue;
			}
		}

		if (tile->size == 0) {
			_logger.debug("skipping download of empty tile");
			continue;
		}

		if (_callback != 0 && isFirstInGroup) {
			_newTileListReceived = false;
			_mutex->unlock();
			int cbRet = _callback(_callbackArg, tileIndex, static_cast<unsigned int>(totalTiles));
			_mutex->lock();

			if (debugEnabled) {
				const char *retName;
				if (cbRet == 1)
					retName = "WPS_CONTINUE";
				else if (cbRet == 0)
					retName = "WPS_STOP";
				else
					retName = "unknown value";
				_logger.debug("WPS_TilingCallback returned %s for tile %d (%s)",
					retName, tileNum, tile->toString().c_str());
			}

			if (_disabled) {
				_logger.debug("tiling disabled after invoking tiling callback");
				return;
			}
			if (_newTileListReceived) {
				_logger.debug("received a new tile list when invoking tiling callback");
				continue;
			}
			if (cbRet != 1) {
				stopDownload(*tile);
				requeueTile(*tile, tileIndex);
				continue;
			}
		}

		if (debugEnabled) {
			_logger.debug("downloading %s tile %u/%u (%s)...",
				tileTypeName(*tile), tileNum, static_cast<unsigned int>(totalTiles),
				tile->toString().c_str());
		}

		openDownloadFile(*tile);
		_inDownloadCall = true;
		if (_client->downloadTile(*tile, tileIndex)) {
			_inDownloadCall = false;
			if (!_downloadFailedDuringCall) {
				++_downloadCount;
				return;
			}
			_downloadFailedDuringCall = false;
		} else {
			if (_logger.isErrorEnabled()) {
				_logger.error("couldn't download %s tile %u/%u (%s)",
					tileTypeName(*tile), tileNum, static_cast<unsigned int>(totalTiles),
					tile->toString().c_str());
			}
			abortDownloadFile();
			stopDownload(*tile);
		}
	}

	_logger.debug("no more tiles to download");
}

/* 0x8101bfc6 */
void Tiling::maybeResumeDownloads()
{
	if (!_resumeScheduled)
		return;
	_resumeScheduled = false;

	if (isDownloading()) {
		_logger.debug("not resuming since tile download already in progress");
		return;
	}
	if (_tilingRQInProgress && (_pendingIncludeAp || _pendingIncludeCell)) {
		_logger.debug("not resuming since tiling request for new tiles is in progress");
		return;
	}
	if (_pendingIncludeAp && !_apDownloadQueue.empty()
		&& _apDownloadTotal == _apDownloadQueue.size()) {
		_logger.debug("not resuming since main tile hasn't been downloaded");
		return;
	}
	if (_pendingIncludeCell && !_cellDownloadQueue.empty()
		&& _cellDownloadTotal == _cellDownloadQueue.size()) {
		_logger.debug("not resuming since main tile hasn't been downloaded");
		return;
	}

	_apDownloadInProgress = !_apDownloadQueue.empty();
	_cellDownloadInProgress = !_cellDownloadQueue.empty();
	_logger.debug("resuming tile downloads");
	downloadNextTile();
}

/* 0x8101c07a */
void Tiling::handleTilingRQFailure()
{
	_logger.debug("handling failure");
	_tilingRQInProgress = false;
	_pendingIncludeAp = false;
	_pendingIncludeCell = false;
	_scanCache->rollbackSnapshot();
}

/* 0x8101c0a6 */
void Tiling::sendPendingTilingRQ()
{
	if (!_tilingRQPending) {
		_logger.debug("no TilingRQ pending");
		return;
	}

	bool includeAp = _pendingIncludeAp;
	bool includeCell = _pendingIncludeCell;
	_tilingRQPending = false;
	_pendingIncludeAp = false;
	_pendingIncludeCell = false;

	if (_logger.isDebugEnabled()) {
		_logger.debug("about to post TilingRQ (ap tiles %s, cell tiles %s)",
			includeAp ? "on" : "off",
			includeCell ? "on" : "off");
	}

	if (includeAp && _apDownloadDisabled) {
		_logger.debug("download of ap tiles is disabled");
		includeAp = false;
	}
	if (includeCell && _cellDownloadDisabled) {
		_logger.debug("download of cell tiles is disabled");
		includeCell = false;
	}

	bool shouldPost = (estimateHistoryXmlSize(*_scanCache->history()) >= 0x7800);
	if (!shouldPost) {
		if (!includeAp && !includeCell) {
			_logger.debug("not posting TilingRQ because history is not full and download is disabled");
			return;
		}

		bool needAp = includeAp;
		bool needCell = includeCell;
		if (needAp && _scanCache->history()->countAPs() == 0) {
			_logger.debug("no APs for TilingRQ");
			needAp = false;
		}
		if (needCell && _scanCache->history()->countCells() == 0) {
			_logger.debug("no cells for TilingRQ");
			needCell = false;
		}
		if (!needAp && !needCell) {
			_logger.debug("no beacons for TilingRQ");
			return;
		}

		const ScanData &latest = _scanCache->history()->front();
		if (needAp && !latest.aps.empty()) {
			unsigned long now = SPI::getTickCountMs();
			if (_nullApCache.contains(latest.aps, now)
				&& !isPeriodicPowerWifiDue(&_periodicPowerWifiTime,
					static_cast<unsigned long>(Config::instance->extPowerWifiTilingRQPeriod))
				&& !apSetsIntersect(_tunedScanData.aps, latest.aps)) {
				_logger.debug("server already returned no tiles for this set of aps");
				needAp = false;
			}
		}
		if (needCell && !latest.cells.empty()) {
			unsigned long now = SPI::getTickCountMs();
			if (_nullCellCache.contains(latest.cells, now)) {
				_logger.debug("server already returned no tiles for this set of cells");
				needCell = false;
			}
		}

		if (!needAp && !needCell) {
			_logger.debug("no need to re-issue TilingRQ");
			return;
		}
	}

	_pendingIncludeAp = includeAp;
	_tilingRQInProgress = true;
	_pendingIncludeCell = includeCell;

	const ScanHistory *snap = _scanCache->takeSnapshot();
	if (_client->postTilingRQ(*snap, includeAp, includeCell)) {
		++_tilingRQCount;
		_lastTilingRQTime = SPI::getTickCountMs();
		if (includeAp
			&& (_periodicPowerWifiTime != kInvalidTimestamp
				|| (_onExternalPower && _onWifi))) {
			_logger.debug("setting periodic power-wifi timer");
			_periodicPowerWifiTime = _lastTilingRQTime;
		}
	} else {
		_logger.debug("unable to post tiling request");
		handleTilingRQFailure();
	}
}

/* 0x8101c350 */
void Tiling::postTilingRQ()
{
	if (_deepSearchDoneEvent->wait(0) != 0) {
		_logger.debug("tiling is not ready in postTilingRQ (deep search is in progress)");
		return;
	}
	SPI::MutexLock lock(_mutex.get());
	sendPendingTilingRQ();
	maybeResumeDownloads();
}

/* 0x8101c396 */
void Tiling::setPowerStatus(SPI::PowerStatus::State state)
{
	SPI::MutexLock lock(_mutex.get());
	_onExternalPower = (state == SPI::PowerStatus::POWER_EXTERNAL);
	if (!_onExternalPower && _periodicPowerWifiTime != kInvalidTimestamp) {
		_logger.debug("clearing periodic power-wifi request timer");
		_periodicPowerWifiTime = kInvalidTimestamp;
		_periodicPowerWifiBgTime = kInvalidTimestamp;
	}
}

/* 0x8101c3f4 */
void Tiling::setWifiConnected(bool connected)
{
	SPI::MutexLock lock(_mutex.get());
	_onWifi = connected;
}

/* 0x8101c414 */
bool Tiling::isBusy()
{
	return _client->isBusy();
}

/* 0x8101c41e */
bool Tiling::isDisabled()
{
	if (_deepSearchDoneEvent->wait(0) != 0) {
		_logger.debug("tiling is not ready (deep search is in progress)");
		return false;
	}
	SPI::MutexLock lock(_mutex.get());
	return _disabled;
}

/* 0x8101c460 */
void Tiling::deepSearchApTiles(const std::vector<AP> &aps)
{
	_deepSearchDoneEvent->clear();
	APResults results;
	std::pair<bool, TileId> found = findApTiles(aps, results, false);
	if (found.first) {
		_mainTileSet.add(found.second);
		if (_logger.isDebugEnabled()) {
			_logger.debug("added %s to main tile set: %s",
				found.second.toString().c_str(),
				_mainTileSet.toString().c_str());
		}
	} else {
		_logger.debug("no aps found");
	}
	_deepSearchDoneEvent->signal();
}

/* 0x8101c544 */
void Tiling::disableTiling()
{
	_logger.info("disabling tiling");
	_cellDownloadDisabled = true;
	_apDownloadDisabled = true;
	_disabled = true;
	_resumeScheduled = false;
	_pendingIncludeCell = false;
	_pendingIncludeAp = false;
	_tilingRQPending = false;
	_newTileListReceived = false;
	_cellDownloadInProgress = false;
	_apDownloadInProgress = false;
	_tilingRQInProgress = false;
	_apTiles.clear();
	_cellTiles.clear();
	_scanCache->clear();
	_nullApCache.clear();
	_nullCellCache.clear();
	_mainTileSet.clear();
	_movedOutOfMainTile = false;
	_apDownloadQueue.clear();
	_cellDownloadQueue.clear();
	_apDownloadTotal = 0;
	_cellDownloadTotal = 0;
	_lastTilingRQTime = kInvalidTimestamp;
	_periodicPowerWifiTime = kInvalidTimestamp;
	_periodicPowerWifiBgTime = kInvalidTimestamp;
	_onExternalPower = false;
	_onWifi = false;
	_tunedScanData.clear();
	_tunedTilingRQCount = 0;
	_tunedDownloadCount = 0;
	_tunedWriteFailures = 0;
	_tilingRQCount = 0;
	_downloadCount = 0;
}

/* 0x8101c610 */
bool Tiling::writeTileData(const TileDescriptor *tile, const char *data, size_t len)
{
	if (len == 0) {
		if (_logger.isWarnEnabled())
			_logger.warn("downloaded empty tile %s portion", tile->toString().c_str());
		return true;
	}

	if (_downloadFile.get() == 0) {
		if (_logger.isErrorEnabled()) {
			_logger.error("can't save tile %s portion due to a previous failure",
				tile->toString().c_str());
		}
		return false;
	}

	if (_downloadFile->write(data, len) < len) {
		_logger.error("failed to write %zu bytes to %s", len, _downloadFilePath.c_str());
		return false;
	}

	if (_logger.isDebugEnabled()) {
		_logger.debug("tile %s portion successfully saved in %s (%zu Kb)",
			tile->toString().c_str(), _downloadFilePath.c_str(), len >> 10);
	}
	return true;
}

/* 0x8101c738 */
bool Tiling::saveDownloadedTile(const TileDescriptor *tile, uint32_t tileIndex)
{
	if (_downloadFile.get() == 0)
		return false;

	_downloadFile->close();
	int fileSize = _downloadFile->size(_downloadFilePath);
	if (fileSize == -1) {
		_logger.error("couldn't get size of the downloaded tile %s",
			_downloadFilePath.c_str());
		abortDownloadFile();
		return false;
	}

	SPI::MutexLock lock(_mutex.get());
	if (_disabled) {
		_logger.debug("tiling disabled when trying to save tile");
		return false;
	}

	TileDescriptor saved(tile->tileId.id, tile->tileId.version, static_cast<unsigned long>(fileSize),
		tile->tileId.isGsm, tile->tileId.isUser, _downloadFilePath);
	collectionForTile(saved).addTile(static_cast<int>(tileIndex), saved);

	_downloadFile.reset(0);
	_downloadFilePath.clear();

	if (!_tunedScanData.empty()
		&& _downloadCount > _tunedDownloadCount
		&& !tile->tileId.isGsm
		&& tile->tileId.isUser) {
		_logger.debug("fetch of tuned data complete");
		_tunedScanData.clear();
	}

	return true;
}

/* 0x8101c866 */
void Tiling::promoteCachedTiles(const TileGroupList &groups)
{
	int index = 0;
	for (TileGroupList::const_iterator git = groups.begin();
		git != groups.end(); ++git, ++index) {
		for (std::list<TileDescriptor>::const_iterator tit = git->tiles.begin();
			tit != git->tiles.end(); ++tit) {
			TileCollection &coll = collectionForTile(*tit);
			const TileDescriptor *cached = coll.findOverlapping(*tit);
			if (cached != 0) {
				if (_logger.isDebugEnabled()) {
					_logger.debug("opening tile %u already in cache (%s) intersecting (%s)",
						static_cast<unsigned int>(index),
						cached->toString().c_str(),
						tit->toString().c_str());
				}
				coll.addTile(index, *cached);
			}
		}
	}
}

/* 0x8101c964 */
void Tiling::filterTilesBySize(const std::list<TileDescriptor> &src,
	std::list<TileDescriptor> &out)
{
	out.clear();
	for (std::list<TileDescriptor>::const_iterator it = src.begin();
		it != src.end(); ++it) {
		size_t maxSize = collectionForTile(*it).maxTotalSize();
		if (it->size > maxSize) {
			if (it == src.begin()) {
				if (_logger.isWarnEnabled()) {
					_logger.warn("main tile %s (%zuB) is bigger than max size (%zuB)",
						it->toString().c_str(),
						static_cast<size_t>(it->size), maxSize);
				}
			} else {
				if (_logger.isWarnEnabled()) {
					_logger.warn("skipping download of tile %s (%zuB) since it is too big (%zuB max)",
						it->toString().c_str(),
						static_cast<size_t>(it->size), maxSize);
				}
				break;
			}
		}
		out.push_back(*it);
	}
}

/* 0x8101ca72 */
void Tiling::buildTileGroups(std::list<TileDescriptor> &primary,
	std::list<TileDescriptor> &secondary, TileGroupList &outGroups)
{
	outGroups.clear();
	while (!primary.empty() || !secondary.empty()) {
		std::list<TileDescriptor> group;
		if (!primary.empty())
			group.splice(group.end(), primary, primary.begin());
		if (!secondary.empty())
			group.splice(group.end(), secondary, secondary.begin());
		outGroups.push_back(TileGroup(group));
	}
}

/* 0x8101cb22 */
void Tiling::buildSingleTileGroups(std::list<TileDescriptor> &src,
	TileGroupList &outGroups)
{
	std::list<TileDescriptor> empty;
	buildTileGroups(src, empty, outGroups);
}

/* 0x8101cb68 */
bool Tiling::isTileListEmptyOrZeroSize(const std::list<TileDescriptor> &tiles)
{
	return tiles.empty() || tiles.begin()->size == 0;
}

/* 0x8101cb7c */
void Tiling::processTilingResponse(const std::list<TileDescriptor> &apTiles,
	const std::list<TileDescriptor> &userApTiles,
	bool userTileFirst,
	const std::list<TileDescriptor> &cellTiles)
{
	bool debugEnabled = _logger.isDebugEnabled();
	SPI::MutexLock lock(_mutex.get());

	bool prioritizeUser = userTileFirst || !_tunedScanData.empty();
	if (_disabled) {
		_logger.debug("tiling disabled when receiving tiling response");
		return;
	}

	const ScanData &snapFront = _scanCache->snapshot()->front();
	if (_pendingIncludeAp && !snapFront.aps.empty() && apTiles.empty()) {
		_logger.debug("adding entry to null ap tile cache");
		unsigned long now = SPI::getTickCountMs();
		_nullApCache.add(snapFront.aps, now);
	}
	if (_pendingIncludeCell && !snapFront.cells.empty() && isTileListEmptyOrZeroSize(cellTiles)) {
		_logger.debug("adding entry to null cell tile cache");
		unsigned long now = SPI::getTickCountMs();
		_nullCellCache.add(snapFront.cells, now);
	}

	_scanCache->clearSnapshot();

	if (_pendingIncludeAp && !apTiles.empty()) {
		const TileDescriptor &mainApTile = apTiles.front();
		if (!_tunedScanData.empty() && _tilingRQCount <= _tunedTilingRQCount) {
			if (debugEnabled) {
				_logger.debug("not adding %s to main tile set since it was requested before this tuning",
					mainApTile.toString().c_str());
			}
		} else if (_mainTileSet.findOverlapping(mainApTile) != 0) {
			if (debugEnabled) {
				_logger.debug("not adding %s to main tile set since it has intersecting tiles: %s",
					mainApTile.toString().c_str(), _mainTileSet.toString().c_str());
			}
		} else {
			_mainTileSet.add(mainApTile);
			if (debugEnabled) {
				_logger.debug("added %s to main tile set: %s",
					mainApTile.toString().c_str(), _mainTileSet.toString().c_str());
			}
		}
	}

	bool wasDownloading = isDownloading();

	if (_pendingIncludeAp
		|| (_apDownloadInProgress && (!apTiles.empty() || !userApTiles.empty()))) {
		std::list<TileDescriptor> primary;
		std::list<TileDescriptor> secondary;
		if (prioritizeUser) {
			filterTilesBySize(userApTiles, primary);
			filterTilesBySize(apTiles, secondary);
		} else {
			filterTilesBySize(apTiles, primary);
			filterTilesBySize(userApTiles, secondary);
		}
		buildTileGroups(primary, secondary, _apDownloadQueue);
		_apDownloadTotal = _apDownloadQueue.size();
		promoteCachedTiles(_apDownloadQueue);
		_apDownloadInProgress = true;
	}

	if (_pendingIncludeCell
		|| (_cellDownloadInProgress && !cellTiles.empty())) {
		std::list<TileDescriptor> filteredCells;
		filterTilesBySize(cellTiles, filteredCells);
		buildSingleTileGroups(filteredCells, _cellDownloadQueue);
		_cellDownloadTotal = _cellDownloadQueue.size();
		promoteCachedTiles(_cellDownloadQueue);
		_cellDownloadInProgress = true;
	}

	if (debugEnabled) {
		_logger.debug("%u ap, %u cell tiles to download",
			static_cast<unsigned int>(_apDownloadTotal),
			static_cast<unsigned int>(_cellDownloadTotal));
	}

	if (wasDownloading) {
		_newTileListReceived = true;
	} else if (isDownloading()) {
		downloadNextTile();
	} else if (_callback != 0) {
		_logger.debug("invoking tiling callback when no tiles received");
		_mutex->unlock();
		_callback(_callbackArg, 0, 0);
		_mutex->lock();
	}

	_movedOutOfMainTile = false;
	_pendingIncludeCell = false;
	_pendingIncludeAp = false;
	_tilingRQInProgress = false;
}

/* 0x8101cf2e */
void Tiling::onTilingResponse(const std::list<TileDescriptor> &tiles)
{
	std::list<TileDescriptor> apTiles;
	std::list<TileDescriptor> userApTiles;
	std::list<TileDescriptor> cellTiles;

	for (std::list<TileDescriptor>::const_iterator it = tiles.begin();
		it != tiles.end(); ++it) {
		if (it->tileId.isGsm)
			cellTiles.push_back(*it);
		else if (it->tileId.isUser)
			userApTiles.push_back(*it);
		else
			apTiles.push_back(*it);
	}

	if (_logger.isDebugEnabled()) {
		_logger.debug("location server returned %zu tiles (%zu ap, %zu user ap, %zu cell)",
			tiles.size(), apTiles.size(), userApTiles.size(), cellTiles.size());
	}

	bool userFirst = !tiles.empty() && tiles.front().tileId.isUser;
	processTilingResponse(apTiles, userApTiles, userFirst, cellTiles);
}

/* 0x8101d01e */
void Tiling::onTilingError(int errorCode, const char *msg)
{
	_logger.error("TilingClient fired tiling failure (%d) %s", errorCode, msg);
	SPI::MutexLock lock(_mutex.get());
	if (_disabled) {
		_logger.debug("tiling disabled when receiving tiling response error");
		return;
	}
	if (errorCode == 4) {
		disableTiling();
		return;
	}

	handleTilingRQFailure();

	const ScanData &latest = _scanCache->history()->front();
	if (_movedOutOfMainTile && !apSetsIntersect(_tunedScanData.aps, latest.aps)) {
		_logger.debug("moved out of main tile, looking up last scan in all tiles");
		deepSearchApTiles(latest.aps);
	}
	_movedOutOfMainTile = false;
}

/* 0x8101d0e4 */
void Tiling::onTileData(const TileDescriptor *tile, const char *data, size_t len)
{
	if (_logger.isDebugEnabled()) {
		_logger.debug("downloaded tile %s portion (%zu bytes)",
			tile->tileId.toString().c_str(), len);
	}

	if (!writeTileData(tile, data, len) && _downloadFile.get() != 0) {
		abortDownloadFile();
		if (!_tunedScanData.empty()
			&& _downloadCount > _tunedDownloadCount
			&& isUserApTile(*tile)) {
			++_tunedWriteFailures;
			if (_tunedWriteFailures >= 3) {
				_logger.debug("cancelling fetch of tuned data because of too many failed attempts to write the tile");
				_tunedScanData.clear();
			}
		}
	}
}

/* 0x8101d1b8 */
void Tiling::onTileComplete(const TileDescriptor *tile, uint32_t tileIndex)
{
	if (_logger.isDebugEnabled())
		_logger.debug("tile %s finished downloading", tile->toString().c_str());

	saveDownloadedTile(tile, tileIndex);

	SPI::MutexLock lock(_mutex.get());
	downloadNextTile();
}

/* 0x8101d242 */
void Tiling::onTileError(const TileDescriptor *tile, int errorCode, const char *msg)
{
	(void)tile;
	_logger.error("TilingClient fired tile download failure (%d) %s", errorCode, msg);
	abortDownloadFile();

	SPI::MutexLock lock(_mutex.get());
	if (_disabled) {
		_logger.debug("tiling disabled when receiving error on tile download");
		return;
	}
	if (errorCode == 4) {
		disableTiling();
		return;
	}
	if (_inDownloadCall) {
		_downloadFailedDuringCall = true;
	} else {
		downloadNextTile();
	}
}

/* 0x8101d2da, 0x8101d2f8 */
void Tiling::onTileCollectionSizeChanged(size_t newSize)
{
	size_t maxSz = _apTiles.maxTotalSize();
	size_t remaining = maxSz - newSize;
	if (remaining < 1)
		remaining = 1;
	_apTiles.setMaxTotalSize(remaining);
}

} /* namespace WPS */
