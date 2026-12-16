#ifndef SKYHOOK_TILING_H
#define SKYHOOK_TILING_H

#include "config.h"
#include "tile_collection.h"
#include "tiling_client.h"
#include "xml_protocol.h"

#include <list>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace WPS {

extern unsigned long kInvalidTimestamp;

typedef int (*TilingCallback)(void *arg, unsigned int tileNumber, unsigned int tileTotal);

/* size 0x2c */
struct TilingConfig {
	std::string dir;
	unsigned long maxSessionSize;
	unsigned long maxTotalSize;
	TilingCallback callback;
	void *callbackArg;

	/* 0x8103664c */
	TilingConfig()
		: dir()
		, maxSessionSize(0)
		, maxTotalSize(0)
		, callback(0)
		, callbackArg(0)
	{
	}

	/* 0x81047f7c */
	bool operator!=(const TilingConfig &other) const
	{
		return dir != other.dir
			|| maxSessionSize != other.maxSessionSize
			|| maxTotalSize != other.maxTotalSize
			|| callback != other.callback
			|| callbackArg != other.callbackArg;
	}

	/* 0x81047fd0 */
	TilingConfig &operator=(const TilingConfig &other)
	{
		dir = other.dir;
		maxSessionSize = other.maxSessionSize;
		maxTotalSize = other.maxTotalSize;
		callback = other.callback;
		callbackArg = other.callbackArg;
		return *this;
	}
};

struct ApSubsetPred {
	__attribute__((always_inline)) bool operator()(
		const std::vector<AP> &sub, const std::vector<AP> &sup) const
	{
		return apSetSubset(sub, sup);
	}
};

struct ApEqualPred {
	bool operator()(const std::vector<AP> &a, const std::vector<AP> &b) const
	{
		return apSetEquals(a, b);
	}
};

struct CellSubsetPred {
	__attribute__((always_inline)) bool operator()(
		const std::vector<SPI::CellTower> &sub,
		const std::vector<SPI::CellTower> &sup) const
	{
		return cellSetSubset(sub, sup);
	}
};

struct CellEqualPred {
	bool operator()(const std::vector<SPI::CellTower> &a,
		const std::vector<SPI::CellTower> &b) const
	{
		return cellSetEquals(a, b);
	}
};

/* size 0x18 */
template <typename Key, typename SubsetPred, typename EqualPred>
class NullTileCache {
public:
	struct Entry {
		Key key;
		bool value;
		unsigned long timestamp;

		/* 0x81051544, 0x810518b8 */
		__attribute__((noinline)) Entry()
			: key()
			, value(false)
			, timestamp(SPI::getTickCountMs())
		{
		}

		Entry(const Key &k, bool v, unsigned long ts)
			: key(k)
			, value(v)
			, timestamp(ts)
		{
		}
	};

	typedef std::list<Entry> EntryList;

	struct Iterator {
		typename EntryList::iterator it;
		EntryList *list;

		Iterator() : it(), list(0) {}
		Iterator(typename EntryList::iterator i, EntryList *l) : it(i), list(l) {}
		Entry &operator*() const { return *it; }
		Entry *operator->() const { return &(*it); }
		Iterator &operator++() { ++it; return *this; }
		bool operator==(const Iterator &o) const { return it == o.it; }
		bool operator!=(const Iterator &o) const { return it != o.it; }
	};

	/* 0x81050c18, 0x81050ecc */
	__attribute__((noinline)) Iterator begin()
	{
		return Iterator(_entries.begin(), &_entries);
	}

	/* 0x81050c24, 0x81050ed8 */
	__attribute__((noinline)) Iterator end()
	{
		return Iterator(_entries.end(), &_entries);
	}

	/* 0x81050c5c, 0x81050f10 */
	__attribute__((noinline)) Iterator erase(Iterator it)
	{
		return Iterator(_entries.erase(it.it), &_entries);
	}

	/* 0x8104e3d8, 0x8104e43c */
	NullTileCache(unsigned long ttl, const char *name, size_t maxSize)
		: _ttl(ttl)
		, _entries()
		, _maxSize(maxSize)
		, _reserved(0)
	{
		(void)name;
	}

	/* 0x81050c90, 0x81050f44 */
	__attribute__((noinline)) void expire(const unsigned long &now)
	{
		Iterator it = begin();
		while (it != end()) {
			if (now - it->timestamp > _ttl)
				it = erase(it);
			else
				++it;
		}
	}

	/* 0x81050cf8, 0x81050fac */
	Entry *findSubset(const Key &key)
	{
		SubsetPred pred;
		for (Iterator it = begin(); it != end(); ++it) {
			if (pred(key, it->key))
				return &(*it);
		}
		return 0;
	}

	/* 0x81050e08, 0x810510bc */
	__attribute__((noinline)) void moveToFront(Iterator it)
	{
		_entries.splice(_entries.begin(), _entries, it.it);
	}

	/* 0x810510f4 */
	void promote(const Key &key)
	{
		EqualPred eq;
		for (Iterator it = begin(); it != end(); ++it) {
			if (eq(it->key, key)) {
				moveToFront(it);
				break;
			}
		}
	}

	/* 0x81050e40, 0x8105115c */
	bool contains(const Key &key, const unsigned long &now)
	{
		expire(now);
		Entry *found = findSubset(key);
		if (found == 0)
			return false;
		promote(found->key);
		return true;
	}

	/* 0x81051374, 0x81051708 */
	__attribute__((noinline)) void removeSubsets(const Key &key)
	{
		SubsetPred pred;
		Iterator it = begin();
		while (it != end()) {
			if (pred(it->key, key))
				it = erase(it);
			else
				++it;
		}
	}

	/* 0x810513f0, 0x81051784 */
	__attribute__((noinline)) Iterator findEqual(
		Iterator first, Iterator last, const Key &key)
	{
		EqualPred eq;
		Iterator it = first;
		while (it != last) {
			if (eq(it->key, key))
				break;
			++it;
		}
		return it;
	}

	/* 0x81051450, 0x810517c4 */
	__attribute__((noinline)) Entry *getEntry(const Key &key)
	{
		Iterator it = findEqual(begin(), end(), key);
		if (it == end())
			return 0;
		moveToFront(it);
		return &(*it);
	}

	/* 0x810515c8, 0x8105193c */
	__attribute__((noinline)) void pushFront(const Entry &entry)
	{
		_entries.push_front(entry);
		if (_entries.size() > _maxSize)
			_entries.resize(_maxSize);
	}

	/* 0x81051608, 0x8105197c */
	__attribute__((noinline)) void put(const Key &key, bool val, const unsigned long &now)
	{
		Entry *existing = getEntry(key);
		if (existing != 0) {
			existing->value = val;
			existing->timestamp = now;
			return;
		}
		pushFront(Entry(key, val, now));
	}

	/* 0x81051690, 0x81051a04 */
	__attribute__((noinline)) void add(const Key &key, const unsigned long &now)
	{
		removeSubsets(key);
		expire(now);
		Key unusedKey;
		(void)unusedKey;
		Entry *existing = getEntry(key);
		if (existing != 0) {
			existing->value = true;
			existing->timestamp = now;
		} else {
			put(key, true, now);
		}
	}

	void clear()
	{
		_entries.clear();
	}

private:
	unsigned long _ttl;
	EntryList _entries;
	size_t _maxSize;
	const void *_reserved;
};

typedef NullTileCache<std::vector<AP>, ApSubsetPred, ApEqualPred> NullApTileCache;
typedef NullTileCache<std::vector<SPI::CellTower>, CellSubsetPred, CellEqualPred> NullCellTileCache;

template <>
inline __attribute__((noinline)) void NullCellTileCache::promote(const std::vector<SPI::CellTower> &key)
{
	CellEqualPred eq;
	for (Iterator it = begin(); it != end(); ++it) {
		if (eq(it->key, key)) {
			moveToFront(it);
			break;
		}
	}
}

template <>
inline __attribute__((always_inline)) void NullApTileCache::promote(const std::vector<AP> &key)
{
	ApEqualPred eq;
	for (Iterator it = begin(); it != end(); ++it) {
		if (eq(it->key, key)) {
			moveToFront(it);
			break;
		}
	}
}

/* size 0x10 */
class MainTileSet {
public:
	/* 0x8104e55c */
	explicit MainTileSet(size_t maxSize)
		: _maxSize(maxSize)
		, _tiles()
	{
	}

	/* 0x8104f864 */
	const TileId *findOverlapping(const TileId &tile) const
	{
		for (std::list<TileId>::const_iterator it = _tiles.begin();
			it != _tiles.end(); ++it) {
			if (it->overlaps(tile))
				return &(*it);
		}
		return 0;
	}

	/* 0x8104ff34 */
	std::string toString() const
	{
		std::string result;
		for (std::list<TileId>::const_iterator it = _tiles.begin();
			it != _tiles.end(); ++it) {
			if (it != _tiles.begin())
				result.append(", ");
			result.append(it->id);
		}
		return result;
	}

	/* 0x81050088 */
	void add(const TileId &tile)
	{
		_tiles.remove(tile);
		_tiles.push_front(tile);
		if (_tiles.size() > _maxSize)
			_tiles.pop_back();
	}

	bool empty() const { return _tiles.empty(); }
	void clear() { _tiles.clear(); }

private:
	size_t _maxSize;
	std::list<TileId> _tiles;
};

/* size 0x10 */
struct TileGroup {
	size_t initialSize;
	std::list<TileDescriptor> tiles;

	/* 0x810505a8 */
	explicit TileGroup(std::list<TileDescriptor> &src)
		: initialSize(src.size())
		, tiles()
	{
		tiles.swap(src);
	}

	/* 0x8104d820 */
	__attribute__((noinline)) ~TileGroup() {}

	/* 0x81050718 */
	__attribute__((noinline)) void pushFront(const TileDescriptor &tile)
	{
		tiles.push_front(tile);
	}

	/* 0x81050840 */
	std::auto_ptr<TileDescriptor> popNext()
	{
		std::auto_ptr<TileDescriptor> result;
		if (!tiles.empty()) {
			result.reset(new TileDescriptor(*tiles.begin()));
			tiles.pop_front();
		}
		return result;
	}
};

/* size 0x37c, vtables 0x81082574, 0x8108259c */
class Tiling : public TilingClient::Listener, public TileCollection::Listener {
public:
	/* 0x8101aa5a */
	Tiling(const Auth &auth, ScanCache *scanCache, const TilingConfig &config);
	/* 0x81051afc, 0x81051bc0 */
	virtual ~Tiling()
	{
		_client->abort();
	}

	/* 0x8101ad14 */
	void abort();
	/* 0x8101b6be */
	void get(const ScanData &scan, APResults &apResults,
		std::vector<CellLocation> &cellResults, bool cellOnly, bool allowTilingRQ);
	/* 0x8101b7ce */
	void scheduleResume();
	/* 0x8101c350 */
	void postTilingRQ();
	/* 0x8101c396 */
	void setPowerStatus(SPI::PowerStatus::State state);
	/* 0x8101c3f4 */
	void setWifiConnected(bool connected);
	/* 0x8101c414 */
	bool isBusy();
	/* 0x8101c41e */
	bool isDisabled();

	/* TilingClient::Listener overrides */
	/* 0x8101cf2e */
	virtual void onTilingResponse(const std::list<TileDescriptor> &tiles);
	/* 0x8101d0e4 */
	virtual void onTileData(const TileDescriptor *tile, const char *data, size_t len);
	/* 0x8101d1b8 */
	virtual void onTileComplete(const TileDescriptor *tile, uint32_t tileIndex);
	/* 0x8101d01e */
	virtual void onTilingError(int errorCode, const char *msg);
	/* 0x8101d242 */
	virtual void onTileError(const TileDescriptor *tile, int errorCode, const char *msg);

	/* TileCollection::Listener override */
	/* 0x8101d2da, 0x8101d2f8 */
	virtual void onTileCollectionSizeChanged(size_t newSize);

private:
	struct DownloadQueuePriority {
		bool inactive;
		size_t downloadedCount;

		/* 0x8105074c */
		bool operator<(const DownloadQueuePriority &other) const
		{
			if (other.inactive < inactive)
				return true;
			if (inactive < other.inactive)
				return false;
			return other.downloadedCount < downloadedCount;
		}
	};

	typedef std::list<TileGroup> TileGroupList;

	/* 0x8101a424 */
	TileCollection &collectionForTile(const TileId &tile);
	/* 0x8101a444 */
	static void splitExtension(const std::string &filename, std::string &base, std::string &ext);
	/* 0x8101a4fe */
	static void splitString(const std::string &str, char delim, std::list<std::string> &out);
	/* 0x8101a5ae */
	bool loadExistingTiles(bool isCell, bool isUser);
	/* 0x8101a9cc */
	std::pair<bool, bool> loadAllExistingTiles();
	/* 0x8101aa2a */
	static unsigned long computeTileQuota(unsigned long totalQuota, bool isCell);
	/* 0x8101ad1e */
	void scheduleTilingRQ(bool includeAp, bool includeCell);
	/* 0x8101ad88 */
	bool isPeriodicPowerWifiDue(unsigned long *timer, unsigned long period);
	/* 0x8101adc8 */
	bool isTilingRQInProgress();
	/* 0x8101ade6 */
	static uint16_t interleaveBits(uint8_t x, uint8_t y);
	/* 0x8101ae12 */
	static std::string computeTileId(double lat, double lon);
	/* 0x8101af2e */
	std::pair<bool, TileId> findApTiles(const std::vector<AP> &aps,
		APResults &outResults, bool openOnly);
	/* 0x8101b2a8 */
	bool lookupApTiles(const std::vector<AP> &aps, APResults &outResults, bool allowTilingRQ);
	/* 0x8101b5a2 */
	bool lookupCellTiles(const ScanData &scan, std::vector<CellLocation> &outResults);
	/* 0x8101b6a4 */
	bool isReady();
	/* 0x8101b81e */
	void stopDownload(const TileId &tile);
	/* 0x8101b836 */
	void abortDownloadFile();
	/* 0x8101b86a */
	std::string buildTilePath(const TileId &tile);
	/* 0x8101b8ec */
	bool openDownloadFile(const TileId &tile);
	/* 0x8101b99e */
	void requeueTile(const TileDescriptor &tile, size_t index);
	/* 0x8101ba22 */
	size_t totalQueuedForTile(const TileId &tile);
	/* 0x8101ba34 */
	std::pair<TileDescriptor *, int> popNextDownloadTile();
	/* 0x8101bb4c */
	bool isDownloading();
	/* 0x8101bb60 */
	static bool isUserApTile(const TileId &tile);
	/* 0x8101bb74 */
	static const char *tileTypeName(const TileId &tile);
	/* 0x8101bb9e */
	void downloadNextTile();
	/* 0x8101bfc6 */
	void maybeResumeDownloads();
	/* 0x8101c07a */
	void handleTilingRQFailure();
	/* 0x8101c0a6 */
	void sendPendingTilingRQ();
	/* 0x8101c460 */
	void deepSearchApTiles(const std::vector<AP> &aps);
	/* 0x8101c544 */
	void disableTiling();
	/* 0x8101c610 */
	bool writeTileData(const TileDescriptor *tile, const char *data, size_t len);
	/* 0x8101c738 */
	bool saveDownloadedTile(const TileDescriptor *tile, uint32_t tileIndex);
	/* 0x8101c866 */
	void promoteCachedTiles(const TileGroupList &groups);
	/* 0x8101c964 */
	void filterTilesBySize(const std::list<TileDescriptor> &src,
		std::list<TileDescriptor> &out);
	/* 0x8101ca72 */
	static void buildTileGroups(std::list<TileDescriptor> &primary,
		std::list<TileDescriptor> &secondary, TileGroupList &outGroups);
	/* 0x8101cb22 */
	static void buildSingleTileGroups(std::list<TileDescriptor> &src,
		TileGroupList &outGroups);
	/* 0x8101cb68 */
	static bool isTileListEmptyOrZeroSize(const std::list<TileDescriptor> &tiles);
	/* 0x8101cb7c */
	void processTilingResponse(const std::list<TileDescriptor> &apTiles,
		const std::list<TileDescriptor> &userApTiles,
		bool userTileFirst,
		const std::list<TileDescriptor> &cellTiles);

	Logger _logger;
	std::string _dir;
	std::string _userDir;
	std::string _cellDir;
	TilingCallback _callback;
	void *_callbackArg;
	std::auto_ptr<SPI::Mutex> _mutex;
	std::auto_ptr<TilingClient> _client;
	bool _tilingRQInProgress;
	bool _apDownloadInProgress;
	bool _cellDownloadInProgress;
	bool _disabled;
	bool _apDownloadDisabled;
	bool _cellDownloadDisabled;
	bool _tilingRQPending;
	bool _pendingIncludeAp;
	bool _pendingIncludeCell;
	bool _newTileListReceived;
	bool _resumeScheduled;
	std::auto_ptr<SPI::Event> _deepSearchDoneEvent;
	ScanCache *_scanCache;
	NullApTileCache _nullApCache;
	NullCellTileCache _nullCellCache;
	TileCollection _apTiles;
	TileCollection _userApTiles;
	TileCollection _cellTiles;
	MainTileSet _mainTileSet;
	bool _movedOutOfMainTile;
	TileGroupList _apDownloadQueue;
	TileGroupList _cellDownloadQueue;
	size_t _apDownloadTotal;
	size_t _cellDownloadTotal;
	bool _inDownloadCall;
	bool _downloadFailedDuringCall;
	std::auto_ptr<SPI::File> _downloadFile;
	std::string _downloadFilePath;
	unsigned long _lastTilingRQTime;
	unsigned long _periodicPowerWifiTime;
	unsigned long _periodicPowerWifiBgTime;
	bool _onExternalPower;
	bool _onWifi;
	ScanData _tunedScanData;
	uint32_t _tunedTilingRQCount;
	uint32_t _tunedDownloadCount;
	uint32_t _tunedWriteFailures;
	uint32_t _tilingRQCount;
	uint32_t _downloadCount;
};

} /* namespace WPS */

SKYHOOK_INLINE_ALLOC(WPS::TileGroup)
SKYHOOK_INLINE_ALLOC(WPS::NullApTileCache::Entry)
SKYHOOK_INLINE_ALLOC(WPS::NullCellTileCache::Entry)

namespace std {
template <>
inline __attribute__((noinline)) void
list<WPS::TileGroup>::push_back(const WPS::TileGroup &val)
{
	this->_Insert(this->_Unchecked_end(), val);
}

template <>
inline __attribute__((noinline)) void
list<WPS::TileGroup>::push_front(const WPS::TileGroup &val)
{
	this->_Insert(this->_Unchecked_begin(), val);
}

template <>
inline __attribute__((noinline))
_List_const_iterator<_List_val<_List_simple_types<WPS::TileGroup>, allocator<WPS::TileGroup>,
	allocator<_List_node<WPS::TileGroup, void *> *>,
	allocator<_List_node<WPS::TileGroup, void *> > > >
_List_const_iterator<_List_val<_List_simple_types<WPS::TileGroup>, allocator<WPS::TileGroup>,
	allocator<_List_node<WPS::TileGroup, void *> *>,
	allocator<_List_node<WPS::TileGroup, void *> > > >::operator++(int)
{
	_List_const_iterator tmp = *this;
	++*this;
	return tmp;
}

template <>
inline __attribute__((noinline))
list<WPS::TileGroup>::iterator
list<WPS::TileGroup>::erase(list<WPS::TileGroup>::const_iterator where)
{
	_Nodeptr pnode = where++._Mynode();
	if (pnode != this->_Myhead) {
		this->_Nextnode(this->_Prevnode(pnode)) = this->_Nextnode(pnode);
		this->_Prevnode(this->_Nextnode(pnode)) = this->_Prevnode(pnode);
		this->_Freenode(pnode);
		--this->_Mysize;
	}
	return this->_Make_iter(where);
}

template <>
inline __attribute__((noinline)) const WPS::TileDescriptor &
list<WPS::TileDescriptor>::front() const
{
	return this->_Myval(this->_Nextnode(this->_Myhead));
}
} /* namespace std */

#endif /* SKYHOOK_TILING_H */
