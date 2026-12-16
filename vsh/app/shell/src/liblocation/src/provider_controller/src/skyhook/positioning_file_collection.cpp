#include "positioning_file_collection.h"

namespace WPS {

namespace {

struct RemoveFileFromCache {
	PositioningFile *target;

	explicit RemoveFileFromCache(PositioningFile *f)
		: target(f)
	{
	}

	/* 0x810429cc */
	__attribute__((noinline)) void operator()(
		std::pair<const int, PositioningFileCollection::APCache *> &entry) const
	{
		PositioningFileCollection::APCache *cache = entry.second;
		PositioningFileCollection::APCache::Iterator it = cache->begin();
		while (it != cache->end()) {
			if (it->second.file == target)
				it = cache->erase(it);
			else
				++it;
		}
	}
};

/* 0x810137b6 */
bool queryFileCell(PositioningFile *file, const CellId &id, CellLocation &outLoc)
{
	if (id.type == SPI::CellId::TYPE_GSM || id.type == SPI::CellId::TYPE_UMTS)
		return file->findCell(id, outLoc);
	return false;
}

/* 0x81013dd4 */
__attribute__((noinline)) CellId copyCellId(const SPI::CellTower &cell)
{
	return cell.id;
}

/* 0x810137ce */
void extractCellIds(const std::vector<SPI::CellTower> &cells, std::list<CellId> &outIds)
{
	for (std::vector<SPI::CellTower>::const_iterator it = cells.begin(); it != cells.end(); ++it)
		outIds.push_back(copyCellId(*it));
}

/* 0x8104285c / 0x8104289c */
template <typename CacheType>
__attribute__((noinline)) void clearCacheMap(std::map<int, CacheType *> &caches)
{
	for (typename std::map<int, CacheType *>::iterator it = caches.begin();
		it != caches.end(); ++it) {
		it->second->clear();
	}
}

/* 0x810428e4 / 0x8104292c */
template <typename CacheType>
__attribute__((noinline)) void deleteCacheMap(std::map<int, CacheType *> &caches)
{
	for (typename std::map<int, CacheType *>::iterator it = caches.begin();
		it != caches.end(); ++it) {
		delete it->second;
	}
}

} /* anonymous namespace */

/* 0x8101213c */
void PositioningFileCollection::initCachesForType(int apType, size_t cacheSize, size_t blacklistSize)
{
	_caches[apType] = new APCache("WPS.API.PositioningFileCollection.Cache", cacheSize, MACEqual());
	_blacklists[apType] = new BlacklistCache("WPS.API.PositioningFileCollection.Blacklist", blacklistSize, MACEqual());
	_allBlacklists[apType] = new BlacklistCache("WPS.API.PositioningFileCollection.AllBlacklist", blacklistSize, MACEqual());
}

/* 0x810121f2 */
PositioningFileCollection::PositioningFileCollection(const Auth &auth, size_t maxOpenFiles)
	: _logger("WPS.API.PositioningFileCollection")
	, _auth(auth)
	, _maxOpenFiles(maxOpenFiles)
	, _caches()
	, _blacklists()
	, _allBlacklists()
	, _openGen(-1)
	, _addGen(-1)
	, _files()
{
	size_t cacheSize = static_cast<size_t>(Config::instance->apCacheMaxSize);
	size_t blacklistSize = static_cast<size_t>(Config::instance->macBlacklistMaxSize);
	initCachesForType(AP_TYPE_NORMAL, cacheSize, blacklistSize);
	initCachesForType(AP_TYPE_STATIC, cacheSize, blacklistSize);
	initCachesForType(AP_TYPE_VENUE, cacheSize, blacklistSize);
}

/* 0x81012298 */
void PositioningFileCollection::clear()
{
	for (FileList::iterator it = _files.begin(); it != _files.end(); ++it)
		delete it->file;
	_files.clear();
	_openGen = -1;
	_addGen = -1;
	clearCacheMap(_caches);
	clearCacheMap(_blacklists);
	clearCacheMap(_allBlacklists);
}

/* 0x8101231a */
PositioningFileCollection::~PositioningFileCollection()
{
	clear();
	deleteCacheMap(_caches);
	deleteCacheMap(_blacklists);
	deleteCacheMap(_allBlacklists);
}

/* 0x810123a6 */
void PositioningFileCollection::removeNode(FileList::iterator it)
{
	PositioningFile *file = it->file;
	if (_logger.isDebugEnabled())
		_logger.debug("removing %s", file->toString().c_str());

	std::for_each(_caches.begin(), _caches.end(), RemoveFileFromCache(file));

	delete file;
	_files.erase(it);
}

/* 0x81012430 */
bool PositioningFileCollection::balanceOpenFiles()
{
	size_t idx = _files.size();
	size_t opened = 0;
	size_t broken = 0;
	FileList::iterator firstClosed = _files.end();
	FileList::iterator it = _files.end();
	FileList::iterator brokenBoundary = _files.end();

	for (; idx != 0; --idx) {
		--it;
		PositioningFile *file = it->file;
		if (idx > _maxOpenFiles) {
			if (file->isOpen()) {
				if (_logger.isDebugEnabled())
					_logger.debug("closing %s", file->toString().c_str());
				file->close();
			}
			firstClosed = it;
		} else {
			size_t prevOpened = opened;
			++opened;
			if (!file->isOpen()) {
				if (_logger.isDebugEnabled())
					_logger.debug("opening %s", file->toString().c_str());
				if (file->open()) {
					++_openGen;
					it->generation = _openGen;
					if (_logger.isDebugEnabled()) {
						_logger.debug("opened %s at generation %d/%d",
						              file->toString().c_str(), _openGen, _addGen);
					}
				} else {
					if (_logger.isWarnEnabled())
						_logger.warn("couldn't open file %s", file->toString().c_str());
					if (broken >= _files.size() - idx) {
						brokenBoundary = it;
					} else {
						FileList::iterator brokenIt = it++;
						_files.splice(brokenBoundary, _files, brokenIt);
						--brokenBoundary;
					}
					++broken;
					opened = prevOpened;
				}
			}
		}
	}

	it = firstClosed;
	while (it != _files.end() && it != brokenBoundary && opened < _maxOpenFiles) {
		if (it->file->open()) {
			++it;
			++opened;
		} else {
			if (_logger.isWarnEnabled())
				_logger.warn("couldn't open file %s", it->file->toString().c_str());
			FileList::iterator brokenIt = it++;
			if (it != brokenBoundary) {
				_files.splice(brokenBoundary, _files, brokenIt);
				brokenBoundary--;
			}
			++broken;
		}
	}

	if (broken != 0)
		_logger.warn("%zu broken files found", broken);
	if (_logger.isDebugEnabled())
		_logger.debug("now %zu of %zu opened (%zu max)", opened, _files.size(), _maxOpenFiles);

	return broken == 0;
}

/* 0x810126dc */
PositioningFileCollection::FileList::iterator PositioningFileCollection::findFile(PositioningFile *file)
{
	for (FileList::iterator it = _files.begin(); it != _files.end(); ++it) {
		if (it->file == file)
			return it;
	}
	return _files.end();
}

/* 0x810126f8 */
std::string PositioningFileCollection::fileNameOrNull(PositioningFile *file)
{
	if (file != NULL)
		return file->toString();
	return std::string("null");
}

/* 0x81012712 */
bool PositioningFileCollection::ensureFileValid(PositioningFile *file)
{
	FileList::iterator it = findFile(file);
	if (balanceOpenFiles()) {
		if (_logger.isDebugEnabled() && !it->file->isOpen())
			_logger.debug("%s kept closed", fileNameOrNull(file).c_str());
		return true;
	}

	if (_logger.isErrorEnabled())
		_logger.error("%s appears to be broken, removing...", fileNameOrNull(file).c_str());
	removeNode(it);
	return false;
}

/* 0x810127d6 */
PositioningFileCollection::FileList::iterator PositioningFileCollection::nodeAtIndex(int index)
{
	FileList::iterator it = _files.begin();
	for (; it != _files.end(); ++it) {
		if (--index < 0)
			break;
	}
	return it;
}

/* 0x810127ee */
PositioningFile *PositioningFileCollection::addFile(int index, const std::string &path)
{
	if (_logger.isDebugEnabled())
		_logger.debug("adding file %s at index %d", path.c_str(), index);

	PositioningFile *file = PositioningFile::create(_auth, path);
	++_openGen;
	++_addGen;
	_files.insert(nodeAtIndex(index), FileEntry(file, _addGen));

	if (ensureFileValid(file)) {
		if (_logger.isDebugEnabled())
			_logger.debug("added file %s at generation %d/%d", file->toString().c_str(), _openGen, _addGen);
		return file;
	}
	return NULL;
}

/* 0x810128c6 */
void PositioningFileCollection::addFiles(const std::vector<std::string> &paths)
{
	int index = 0;
	for (std::vector<std::string>::const_iterator it = paths.begin(); it != paths.end(); ++it) {
		addFile(index++, *it);
	}
}

/* 0x810128f0 */
PositioningFile *PositioningFileCollection::topFile(const HitStats &stats)
{
	if (!stats.empty())
		return stats.begin()->second;
	return NULL;
}

/* 0x81012900 */
size_t PositioningFileCollection::topCount(const HitStats &stats)
{
	if (!stats.empty())
		return stats.begin()->first;
	return 0;
}

/* 0x81012910 */
size_t PositioningFileCollection::totalCount(const HitStats &stats)
{
	size_t total = 0;
	for (HitStats::const_iterator it = stats.begin(); it != stats.end(); ++it)
		total += it->first;
	return total;
}

/* 0x81012954 */
void PositioningFileCollection::logHitStats(size_t totalQueried, const HitStats &stats)
{
	if (_logger.isDebugEnabled()) {
		if (!stats.empty()) {
			size_t found = totalCount(stats);
			size_t most = topCount(stats);
			PositioningFile *best = topFile(stats);
			std::string name = fileNameOrNull(best);
			_logger.debug("found %zu points of total %zu, most points (%zu) found in %s",
			              found, totalQueried, most, name.c_str());
		} else {
			_logger.debug("no points of %zu found", totalQueried);
		}
	}
}

/* 0x81043454 */
void PositioningFileCollection::buildAPHitStats(const std::map<PositioningFile *, APResults> &resultsByFile,
                                                HitStats &outStats)
{
	for (std::map<PositioningFile *, APResults>::const_iterator it = resultsByFile.begin();
	     it != resultsByFile.end(); ++it) {
		std::set<MAC> macs;
		it->second.collectMacs(macs);
		outStats.insert(HitStats::value_type(macs.size(), it->first));
	}
}

/* 0x81046b30 */
void PositioningFileCollection::buildCellHitStats(
	const std::map<PositioningFile *, std::vector<CellLocation> > &resultsByFile,
	HitStats &outStats)
{
	for (std::map<PositioningFile *, std::vector<CellLocation> >::const_iterator it = resultsByFile.begin();
	     it != resultsByFile.end(); ++it) {
		outStats.insert(HitStats::value_type(it->second.size(), it->first));
	}
}

/* 0x81012a02 */
void PositioningFileCollection::logAPHitStats(const std::map<PositioningFile *, APResults> &resultsByFile,
                                              const std::vector<AP> &aps)
{
	if (_logger.isDebugEnabled()) {
		HitStats stats;
		buildAPHitStats(resultsByFile, stats);
		logHitStats(aps.size(), stats);
	}
}

/* 0x81012a7c */
void PositioningFileCollection::promoteFiles(const HitStats &stats)
{
	FileList::iterator pos = _files.begin();
	for (HitStats::const_iterator it = stats.begin(); it != stats.end(); ++it) {
		FileList::iterator node = findFile(it->second);
		if (_logger.isDebugEnabled())
			_logger.debug("promoting %s (%zu points found)", node->file->toString().c_str(), it->first);
		_files.splice(pos, _files, node);
	}
}

/* 0x81012b28 */
PositioningFileCollection::BlacklistCache *PositioningFileCollection::getBlacklist(bool allFiles, int apType)
{
	if (allFiles)
		return _allBlacklists[apType];
	return _blacklists[apType];
}

/* 0x81012b66 */
int PositioningFileCollection::getGeneration(bool allFiles) const
{
	return allFiles ? _addGen : _openGen;
}

/* 0x81012b72 */
void PositioningFileCollection::addToBlacklist(const SearchMap &remaining, bool allFiles)
{
	int gen = getGeneration(allFiles);
	for (SearchMap::const_iterator it = remaining.begin(); it != remaining.end(); ++it) {
		for (std::map<int, int>::const_iterator tit = it->second.begin(); tit != it->second.end(); ++tit) {
			BlacklistCache *bl = getBlacklist(allFiles, tit->first);
			bl->put(it->first, gen);
		}
	}
}

/* 0x81012c00 */
void PositioningFileCollection::addAPResult(int apType, APResults &results, const APLocation &loc, int32_t venueId)
{
	switch (apType) {
	case AP_TYPE_NORMAL:
		results.addNormalAP(loc);
		break;
	case AP_TYPE_STATIC:
		results.addStaticAP(loc);
		break;
	case AP_TYPE_VENUE:
		results.addVenueAP(loc, venueId);
		break;
	default:
		break;
	}
}

/* 0x81012c32 */
void PositioningFileCollection::addToCache(int apType, PositioningFile *file, const APLocation &loc, int32_t venueId)
{
	CachedAP entry;
	entry.file = file;
	entry.loc = loc;
	entry.venueId = venueId;
	_caches[apType]->put(loc.mac, entry);

	if (_logger.isDebugEnabled()) {
		APCache *cache = _caches[apType];
		_logger.debug("added %s to %d cache, remaining cache size is %zu",
		              loc.mac.toString().c_str(), apType, cache->maxSize() - cache->size());
	}
}

/* 0x81012cfa */
bool PositioningFileCollection::queryFileAP(int apType,
                                            PositioningFile *file,
                                            const MAC &mac,
                                            APLocation &outLoc,
                                            int32_t &outVenueId)
{
	switch (apType) {
	case AP_TYPE_NORMAL:
		outVenueId = -1;
		return file->findAP(mac, outLoc);
	case AP_TYPE_STATIC:
		outVenueId = -1;
		return file->findStaticAP(mac, outLoc);
	case AP_TYPE_VENUE:
		return file->findVenueAP(mac, outLoc, outVenueId);
	default:
		return false;
	}
}

/* 0x81012d52 */
bool PositioningFileCollection::searchFile(FileList::iterator it,
                                           SearchMap &remaining,
                                           std::map<PositioningFile *, APResults> &resultsByFile,
                                           bool allFiles)
{
	PositioningFile *file = it->file;
	int gen = getGeneration(allFiles);

	SearchMap::iterator mit = remaining.begin();
	while (mit != remaining.end()) {
		std::map<int, int>::iterator tit = mit->second.begin();
		while (tit != mit->second.end()) {
			int apType = tit->first;
			if (tit->second < gen) {
				APLocation loc;
				int32_t venueId = -1;
				if (!queryFileAP(apType, file, mit->first, loc, venueId))
					return false;
				if (loc.mac == MAC()) {
					++tit;
				} else {
					addToCache(apType, file, loc, venueId);
					addAPResult(apType, resultsByFile[file], loc, venueId);
					std::map<int, int>::iterator eraseIt = tit++;
					mit->second.erase(eraseIt);
				}
			} else {
				++tit;
			}
		}

		SearchMap::iterator cur = mit++;
		if (cur->second.empty())
			remaining.erase(cur);
	}
	return true;
}

/* 0x81012e7c */
void PositioningFileCollection::searchClosedFile(FileList::iterator it,
                                                 SearchMap &remaining,
                                                 std::map<PositioningFile *, APResults> &resultsByFile,
                                                 std::vector<PositioningFile *> &outBroken)
{
	PositioningFile *file = it->file;
	if (file->open() && searchFile(it, remaining, resultsByFile, true)) {
		file->close();
	} else {
		if (_logger.isWarnEnabled())
			_logger.warn("error reading from %s, file is broken", file->toString().c_str());
		if (file->isOpen())
			file->close();
		outBroken.push_back(file);
		removeNode(it);
	}
}

/* 0x81012f44 */
size_t PositioningFileCollection::countUnresolved(const SearchMap &remaining, const std::set<int> &apTypes)
{
	size_t count = 0;
	for (SearchMap::const_iterator it = remaining.begin(); it != remaining.end(); ++it) {
		if (it->second.size() >= apTypes.size())
			++count;
	}
	return count;
}

/* 0x81012f90 */
void PositioningFileCollection::populateBlacklistGens(SearchMap &remaining, bool allFiles)
{
	(void)getGeneration(allFiles);
	for (SearchMap::iterator mit = remaining.begin(); mit != remaining.end(); ++mit) {
		for (std::map<int, int>::iterator tit = mit->second.begin(); tit != mit->second.end(); ++tit) {
			BlacklistCache *bl = getBlacklist(allFiles, tit->first);
			int *gen = bl->get(bl->eq(), mit->first, NULL);
			tit->second = (gen != NULL) ? *gen : -1;
		}
	}
}

/* 0x8101302c */
void PositioningFileCollection::searchClosedFiles(SearchMap &remaining,
                                                  std::map<PositioningFile *, APResults> &resultsByFile,
                                                  std::vector<PositioningFile *> &outBroken,
                                                  std::set<int> apTypes,
                                                  const std::vector<AP> &aps)
{
	if (remaining.empty()) {
		_logger.debug("no aps left to search for in closed files");
		return;
	}
	if (_files.size() <= _maxOpenFiles) {
		_logger.debug("no closed files to search");
		return;
	}

	if (_logger.isDebugEnabled()) {
		_logger.debug("searching for %zu/%zu/%zu aps in closed files",
		              countUnresolved(remaining, apTypes), remaining.size(), aps.size());
	}

	populateBlacklistGens(remaining, true);

	FileList::iterator it = _files.begin();
	while (it != _files.end() && it->file->isOpen())
		++it;

	if (it != _files.begin() && it != _files.end()) {
		FileList::iterator lruIt = it;
		--lruIt;
		PositioningFile *lruFile = lruIt->file;
		if (_logger.isDebugEnabled())
			_logger.debug("closing the LRU open file %s before the deep search", lruFile->toString().c_str());
		lruFile->close();
	}

	while (it != _files.end()) {
		HitStats stats;
		buildAPHitStats(resultsByFile, stats);
		size_t best = topCount(stats);
		if (countUnresolved(remaining, apTypes) <= best) {
			if (_logger.isDebugEnabled()) {
				size_t left = countUnresolved(remaining, apTypes);
				PositioningFile *bestFile = topFile(stats);
				_logger.debug("majority of aps (%zu, %zu left) was already found in %s, stopping",
				              best, left, fileNameOrNull(bestFile).c_str());
			}
			break;
		}
		FileList::iterator cur = it++;
		searchClosedFile(cur, remaining, resultsByFile, outBroken);
	}

	if (it == _files.end())
		addToBlacklist(remaining, true);

	HitStats finalStats;
	buildAPHitStats(resultsByFile, finalStats);
	promoteFiles(finalStats);
	balanceOpenFiles();
	logAPHitStats(resultsByFile, aps);
}

/* 0x8101326c */
void PositioningFileCollection::searchOpenFiles(SearchMap &remaining,
                                                std::map<PositioningFile *, APResults> &resultsByFile,
                                                std::vector<PositioningFile *> &outBroken,
                                                std::set<int> apTypes,
                                                const std::vector<AP> &aps)
{
	if (remaining.empty()) {
		_logger.debug("no aps left to search for in open files");
		return;
	}

	if (_logger.isDebugEnabled()) {
		_logger.debug("searching for %zu/%zu/%zu aps in open files",
		              countUnresolved(remaining, apTypes), remaining.size(), aps.size());
	}

	populateBlacklistGens(remaining, false);
	size_t unresolvedBefore = countUnresolved(remaining, apTypes);

	for (FileList::iterator it = _files.begin(); it != _files.end() && it->file->isOpen(); ++it) {
		if (!searchFile(it, remaining, resultsByFile, false)) {
			if (_logger.isWarnEnabled())
				_logger.warn("error reading from %s, file is broken", it->file->toString().c_str());
			outBroken.push_back(it->file);
			removeNode(it);
		}
	}

	if (countUnresolved(remaining, apTypes) < unresolvedBefore) {
		HitStats stats;
		buildAPHitStats(resultsByFile, stats);
		promoteFiles(stats);
	}

	addToBlacklist(remaining, false);
	logAPHitStats(resultsByFile, aps);
}

/* 0x810133f6 */
void PositioningFileCollection::searchCache(SearchMap &remaining,
                                            std::map<PositioningFile *, APResults> &resultsByFile,
                                            std::set<int> apTypes,
                                            const std::vector<AP> &aps)
{
	if (remaining.empty()) {
		_logger.debug("no APs to search for");
		return;
	}

	if (_logger.isDebugEnabled())
		_logger.debug("searching for %zu aps in cache", remaining.size());

	size_t unresolvedBefore = countUnresolved(remaining, apTypes);

	SearchMap::iterator mit = remaining.begin();
	while (mit != remaining.end()) {
		std::map<int, int>::iterator tit = mit->second.begin();
		while (tit != mit->second.end()) {
			int apType = tit->first;
			APCache *cache = _caches.find(apType)->second;
			CachedAP *hit = cache->get(cache->eq(), mit->first, NULL);
			if (hit != NULL) {
				addAPResult(apType, resultsByFile[hit->file], hit->loc, hit->venueId);
				std::map<int, int>::iterator eraseIt = tit++;
				mit->second.erase(eraseIt);
			} else {
				++tit;
			}
		}

		SearchMap::iterator cur = mit++;
		if (cur->second.empty())
			remaining.erase(cur);
	}

	if (countUnresolved(remaining, apTypes) < unresolvedBefore) {
		HitStats stats;
		buildAPHitStats(resultsByFile, stats);
		promoteFiles(stats);
		balanceOpenFiles();
	}

	logAPHitStats(resultsByFile, aps);
}

/* 0x81013556 */
PositioningFileCollection::SearchMap PositioningFileCollection::buildSearchMap(const std::vector<AP> &aps,
                                                                               const std::set<int> &apTypes)
{
	SearchMap result;
	if (apTypes.empty())
		return result;

	std::map<int, int> typeMap;
	for (std::set<int>::const_iterator it = apTypes.begin(); it != apTypes.end(); ++it)
		typeMap[*it] = -1;

	for (std::vector<AP>::const_iterator it = aps.begin(); it != aps.end(); ++it) {
		std::map<int, int> &entry = result[it->mac];
		entry.insert(typeMap.begin(), typeMap.end());
	}
	return result;
}

/* 0x81013604 */
void PositioningFileCollection::findAPsInternal(const std::vector<AP> &aps,
                                                std::map<PositioningFile *, APResults> &resultsByFile,
                                                std::vector<PositioningFile *> &outBroken,
                                                bool openOnly,
                                                const std::set<int> &apTypes)
{
	if (_files.empty()) {
		_logger.debug("no files to search in");
		resultsByFile.clear();
		outBroken.clear();
		return;
	}
	if (apTypes.empty()) {
		_logger.warn("no AP types specified to search for");
		resultsByFile.clear();
		outBroken.clear();
		return;
	}

	SearchMap remaining = buildSearchMap(aps, apTypes);
	searchCache(remaining, resultsByFile, apTypes, aps);
	searchOpenFiles(remaining, resultsByFile, outBroken, apTypes, aps);
	if (!openOnly)
		searchClosedFiles(remaining, resultsByFile, outBroken, apTypes, aps);
}

/* 0x81013706 */
PositioningFile *PositioningFileCollection::findAPs(const std::vector<AP> &aps,
                                                    APResults &outResults,
                                                    std::vector<PositioningFile *> &outBroken,
                                                    bool openOnly,
                                                    const std::set<int> &apTypes)
{
	std::map<PositioningFile *, APResults> resultsByFile;
	findAPsInternal(aps, resultsByFile, outBroken, openOnly, apTypes);
	if (resultsByFile.empty())
		return NULL;

	size_t bestCount = 0;
	PositioningFile *bestFile = NULL;
	for (std::map<PositioningFile *, APResults>::const_iterator it = resultsByFile.begin();
	     it != resultsByFile.end(); ++it) {
		outResults.append(it->second);
		size_t count = it->second.uniqueMacCount();
		if (count > bestCount) {
			bestCount = count;
			bestFile = it->first;
		}
	}
	return bestFile;
}

/* 0x81013820 */
void normalizeCells(std::vector<SPI::CellTower> &cells)
{
	if (cells.empty())
		return;

	Logger logger("WPS.API.CellTowerUtils.normalizeCells");
	bool debugEnabled = logger.isDebugEnabled();

	std::vector<SPI::CellTower> filtered;
	filtered.reserve(cells.size());

	for (size_t i = 0; i < cells.size(); ++i) {
		SPI::CellTower &cell = cells[i];
		if (cell.id.mcc < 200 || (cell.id.mcc >= 800 && cell.id.mcc < 900)) {
			if (debugEnabled)
				logger.debug("ignore cell w/ reserved mcc: %s", cell.toString().c_str());
			continue;
		}
		if (cell.id.lac == 0 || cell.id.lac == 65534) {
			if (debugEnabled)
				logger.debug("ignore cell w/ reserved lac: %s", cell.toString().c_str());
			continue;
		}

		int16_t rssi = cell.rssi;
		int16_t clamped = rssi;
		int16_t minRssi = static_cast<int16_t>(Config::instance->minCellRssi);
		int16_t maxRssi = static_cast<int16_t>(Config::instance->maxCellRssi);

		if (rssi < minRssi) {
			if (debugEnabled) {
				logger.debug("signal (%d) of cell (%s) is too weak, setting it to %d",
				             static_cast<int>(rssi), cell.toString().c_str(), static_cast<int>(minRssi));
			}
			clamped = minRssi;
		} else if (rssi > maxRssi) {
			if (debugEnabled) {
				logger.debug("signal (%d) of cell (%s) is too strong, setting it to %d",
				             static_cast<int>(rssi), cell.toString().c_str(), static_cast<int>(maxRssi));
			}
			clamped = maxRssi;
		}

		if (rssi != clamped) {
			cell = SPI::CellTower(cell.id, cell.timing, clamped, cell.timestamp);
		}
		filtered.push_back(cell);
	}

	cells.swap(filtered);
}

/* 0x81013a04 */
PositioningFile *PositioningFileCollection::findCells(const std::vector<SPI::CellTower> &cells,
                                                      std::vector<CellLocation> &outResults,
                                                      std::vector<PositioningFile *> &outBroken)
{
	std::vector<SPI::CellTower> normalized(cells);
	normalizeCells(normalized);

	std::list<CellId> remaining;
	extractCellIds(normalized, remaining);

	std::map<PositioningFile *, std::vector<CellLocation> > resultsByFile;

	for (FileList::iterator it = _files.begin(); it != _files.end() && it->file->isOpen(); ++it) {
		std::list<CellId>::iterator cit = remaining.begin();
		while (cit != remaining.end()) {
			CellLocation loc;
			if (!queryFileCell(it->file, *cit, loc)) {
				if (_logger.isWarnEnabled())
					_logger.warn("error reading from %s, file is broken", it->file->toString().c_str());
				outBroken.push_back(it->file);
				removeNode(it);
			}
			if (loc.id.type == SPI::CellId::TYPE_UNKNOWN || loc.id.compare(*cit) != 0) {
				++cit;
			} else {
				outResults.push_back(loc);
				resultsByFile[it->file].push_back(loc);
				cit = remaining.erase(cit);
			}
		}
	}

	HitStats stats;
	buildCellHitStats(resultsByFile, stats);
	promoteFiles(stats);
	logHitStats(normalized.size(), stats);
	return topFile(stats);
}

/* 0x81013b9a */
PositioningFile *PositioningFileCollection::popBack()
{
	if (_files.empty())
		return NULL;

	FileList::iterator it = _files.end();
	--it;
	PositioningFile *file = it->file;
	if (_logger.isDebugEnabled())
		_logger.debug("popping %s", file->toString().c_str());
	removeNode(it);
	return file;
}

/* 0x81013c1a */
void PositioningFileCollection::removeFile(PositioningFile *file)
{
	FileList::iterator it = findFile(file);
	if (it == _files.end()) {
		if (_logger.isWarnEnabled())
			_logger.warn("couldn't remove %s (not found)", fileNameOrNull(file).c_str());
		return;
	}
	removeNode(it);
	balanceOpenFiles();
}

/* 0x81013caa */
bool PositioningFileCollection::moveToIndex(FileList::iterator it, int index)
{
	PositioningFile *file = it->file;
	FileList::iterator target = nodeAtIndex(index);
	if (target == it)
		return false;

	_files.splice(target, _files, it);
	if (_logger.isDebugEnabled())
		_logger.debug("moved %s to index %d", file->toString().c_str(), index);
	return true;
}

/* 0x81013d3a */
bool PositioningFileCollection::promoteFile(int index, PositioningFile *file)
{
	FileList::iterator it = findFile(file);
	if (it == _files.end()) {
		if (_logger.isErrorEnabled())
			_logger.error("couldn't promote %s (not found)", fileNameOrNull(file).c_str());
		return false;
	}
	if (!moveToIndex(it, index))
		return true;
	return ensureFileValid(file);
}

} /* namespace WPS */
