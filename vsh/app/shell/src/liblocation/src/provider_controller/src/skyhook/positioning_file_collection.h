#ifndef SKYHOOK_POSITIONING_FILE_COLLECTION_H
#define SKYHOOK_POSITIONING_FILE_COLLECTION_H

#include "config.h"
#include "positioning_file.h"
#include "tile_format.h"
#include "xml_protocol.h"

#include <functional>
#include <algorithm>
#include <iterator>
#include <list>
#include <map>
#include <set>
#include <stdint.h>
#include <string>
#include <utility>
#include <vector>

namespace std {
#ifdef SKYHOOK_NOINLINE_SET_MAC_BEGIN
template <>
inline __attribute__((noinline))
_Tree<_Tset_traits<WPS::MAC, less<WPS::MAC>, allocator<WPS::MAC>, false> >::const_iterator
_Tree<_Tset_traits<WPS::MAC, less<WPS::MAC>, allocator<WPS::MAC>, false> >::begin() _NOEXCEPT
{
	return const_iterator(this->_Lmost(), this);
}
#endif
template <>
inline __attribute__((noinline))
_Tree<_Tmap_traits<int32_t, vector<WPS::APLocation>, less<int32_t>,
	allocator<pair<const int32_t, vector<WPS::APLocation> > >, false> >::_Nodeptr
_Tree<_Tmap_traits<int32_t, vector<WPS::APLocation>, less<int32_t>,
	allocator<pair<const int32_t, vector<WPS::APLocation> > >, false> >::_Lbound(
	const int32_t &keyval) const
{
	_Nodeptr pnode = this->_Root();
	_Nodeptr wherenode = this->_Myhead;
	while (!this->_Isnil(pnode)) {
		if (this->comp(this->_Key(pnode), keyval)) {
			pnode = this->_Right(pnode);
		} else {
			wherenode = pnode;
			pnode = this->_Left(pnode);
		}
	}
	return wherenode;
}

template <>
inline __attribute__((noinline))
_Tree<_Tmap_traits<int32_t, vector<WPS::APLocation>, less<int32_t>,
	allocator<pair<const int32_t, vector<WPS::APLocation> > >, false> >::const_iterator
_Tree<_Tmap_traits<int32_t, vector<WPS::APLocation>, less<int32_t>,
	allocator<pair<const int32_t, vector<WPS::APLocation> > >, false> >::find(
	const int32_t &keyval) const
{
	const_iterator where = lower_bound(keyval);
	return (where == end() || this->comp(keyval, this->_Key(where._Mynode()))) ? end() : where;
}
} /* namespace std */

namespace WPS {

enum APType {
	AP_TYPE_NORMAL = 1,
	AP_TYPE_STATIC = 2,
	AP_TYPE_VENUE = 4
};

struct MACEqual {
	bool operator()(const MAC &a, const MAC &b) const
	{
		return a == b;
	}
};

/* size 0x14 */
template <typename Key, typename Value, typename Eq = MACEqual>
class LRUCache {
public:
	typedef std::pair<Key, Value> Entry;
	typedef std::list<Entry> ListType;
	typedef ListType EntryList;
	typedef typename ListType::const_iterator ConstIterator;

	struct Iterator {
		typename ListType::iterator it;
		ListType *list;

		Iterator() : it(), list(0) {}
		Iterator(typename ListType::iterator i, ListType *l) : it(i), list(l) {}
		Entry &operator*() const { return *it; }
		Entry *operator->() const { return &(*it); }
		Iterator &operator++() { ++it; return *this; }
		bool operator==(const Iterator &o) const { return it == o.it; }
		bool operator!=(const Iterator &o) const { return it != o.it; }
	};

	/* 0x81043504 / 0x8104418c */
	__attribute__((noinline)) Iterator begin()
	{
		return Iterator(_entries.begin(), &_entries);
	}

	/* 0x81043510 / 0x81044198 / 0x81058eb0 / 0x810593c8 */
	__attribute__((noinline)) Iterator end()
	{
		return Iterator(_entries.end(), &_entries);
	}

	/* 0x81042998 */
	__attribute__((noinline)) Iterator erase(Iterator it)
	{
		return Iterator(_entries.erase(it.it), &_entries);
	}

	/* 0x81041cd4 / 0x81042214 / 0x8104ccb8 */
	__attribute__((noinline)) LRUCache(const char *name, size_t maxSize, const Eq &eq = Eq())
		: _entries(std::allocator<Entry>())
		, _maxSize(maxSize)
		, _eq(eq)
	{
		(void)name;
	}

	/* 0x81030f64 / 0x81042828 / 0x8104283c */
	~LRUCache()
	{
	}

	void clear() { _entries.clear(); }
	size_t size() const { return _entries.size(); }
	size_t maxSize() const { return _maxSize; }

	/* 0x81043518 */
	static Iterator findEntry(const Eq &eq, Iterator first, Iterator last, const Key &key)
	{
		Iterator it = first;
		while (it != last) {
			if (eq(key, it->first))
				break;
			++it;
		}
		return it;
	}

	/* 0x810435f0 / 0x81044278 / 0x81058ff0 / 0x810594b0 */
	__attribute__((noinline)) void promote(Iterator it)
	{
		_entries.splice(_entries.begin(), _entries, it.it);
	}

	/* 0x81043628 / 0x810442b0 */
	Value *get(const Eq &eq, const Key &key, Key *outKey)
	{
		Iterator it = findEntry(eq, begin(), end(), key);
		if (it == end())
			return NULL;
		promote(it);
		if (outKey != NULL)
			*outKey = it->first;
		return &it->second;
	}

	/* 0x8104379c / 0x8104446c */
	__attribute__((noinline)) void pushFront(const Entry &entry)
	{
		_entries.push_front(entry);
		if (_entries.size() > _maxSize)
			_entries.resize(_maxSize);
	}

	/* 0x810437dc / 0x810444ac / 0x81059354 / 0x8105974c */
	__attribute__((noinline)) bool put(const Key &key, const Value &value)
	{
		Key existingKey;
		(void)existingKey;
		Value *existing = get(_eq, key, NULL);
		if (existing != NULL) {
			*existing = value;
			return false;
		}
		insertFront(key, value);
		return true;
	}

	template <typename Pred>
	void removeIf(Pred pred)
	{
		Iterator it = begin();
		while (it != end()) {
			if (pred(it->second))
				it = erase(it);
			else
				++it;
		}
	}

	template <typename Finder>
	Value *find(const Finder &finder, const Key &key, Key *matchedKey = NULL)
	{
		Iterator it = finder(begin(), end(), key);
		if (it == end())
			return NULL;
		_entries.splice(_entries.begin(), _entries, it.it);
		if (matchedKey != NULL)
			*matchedKey = it->first;
		return &it->second;
	}

	Value *findExact(const Key &key, Key *matchedKey = NULL)
	{
		return get(_eq, key, matchedKey);
	}

	/* 0x81059298 / 0x810596d4 */
	Value &insertFront(const Key &key, const Value &value)
	{
		pushFront(Entry(std::make_pair(key, value)));
		return _entries.front().second;
	}

	/* 0x8105a6c8 */
	__attribute__((noinline)) void pushBack(const Entry &entry)
	{
		_entries.push_back(entry);
		if (_entries.size() > _maxSize)
			_entries.resize(_maxSize);
	}

	template <typename ValuePred>
	void filter(const ValuePred &pred, LRUCache &out) const
	{
		out._entries.clear();
		for (ConstIterator it = _entries.begin(); it != _entries.end(); ++it) {
			if (pred(it->second))
				out.pushBack(Entry(std::make_pair(it->first, it->second)));
		}
	}

	const Eq &eq() const { return _eq; }

private:
	ListType _entries;
	size_t _maxSize;
	Eq _eq;
};

/* size 0x38 */
struct CachedAP {
	PositioningFile *file;
	APLocation loc;
	int32_t venueId;

	/* 0x81044130 */
	CachedAP() : file(NULL), loc(), venueId(0) {}
};

/* size 0x2c */
struct APResults {
	std::vector<APLocation> normalAPs;
	std::vector<APLocation> staticAPs;
	std::map<int32_t, std::vector<APLocation> > venueAPs;

	/* 0x810445f0 */
	APResults() : normalAPs(), staticAPs(), venueAPs() {}

	/* 0x81043a78 */
	__attribute__((noinline)) void addNormalAP(const APLocation &loc)
	{
		if (!(loc.mac == MAC()))
			normalAPs.push_back(loc);
	}

	/* 0x81043ab8 */
	__attribute__((noinline)) void addStaticAP(const APLocation &loc)
	{
		if (!(loc.mac == MAC()))
			staticAPs.push_back(loc);
	}

	/* 0x810440e4 */
	__attribute__((noinline)) void addVenueAP(const APLocation &loc, int32_t venueId)
	{
		if (!(loc.mac == MAC()))
			venueAPs[venueId].push_back(loc);
	}

	struct ExtractMac {
		MAC operator()(const APLocation &ap) const { return ap.mac; }
	};

	/* 0x81043150 */
	static void collectVecMacs(const std::vector<APLocation> &vec, std::set<MAC> &out)
	{
		std::transform(vec.begin(), vec.end(), std::inserter(out, out.begin()), ExtractMac());
	}

	/* 0x81043194 */
	void collectMacs(std::set<MAC> &out) const
	{
		collectVecMacs(normalAPs, out);
		collectVecMacs(staticAPs, out);
		for (std::map<int32_t, std::vector<APLocation> >::const_iterator it = venueAPs.begin();
		     it != venueAPs.end(); ++it) {
			collectVecMacs(it->second, out);
		}
	}

	/* 0x810461e8 */
	__attribute__((noinline)) size_t uniqueMacCount() const
	{
		std::set<MAC> macs;
		collectMacs(macs);
		return macs.size();
	}

	/* 0x81046168 */
	void append(const APResults &other)
	{
		normalAPs.insert(normalAPs.end(), other.normalAPs.begin(), other.normalAPs.end());
		staticAPs.insert(staticAPs.end(), other.staticAPs.begin(), other.staticAPs.end());
		for (std::map<int32_t, std::vector<APLocation> >::const_iterator it = other.venueAPs.begin();
		     it != other.venueAPs.end(); ++it) {
			std::vector<APLocation> &dst = venueAPs[it->first];
			dst.insert(dst.end(), it->second.begin(), it->second.end());
		}
	}

	/* 0x810484dc */
	void mergeMissing(const APResults &other)
	{
		if (normalAPs.empty())
			normalAPs.insert(normalAPs.end(), other.normalAPs.begin(), other.normalAPs.end());
		if (staticAPs.empty())
			staticAPs.insert(staticAPs.end(), other.staticAPs.begin(), other.staticAPs.end());
		for (std::map<int32_t, std::vector<APLocation> >::const_iterator it = other.venueAPs.begin();
		     it != other.venueAPs.end(); ++it) {
			std::map<int32_t, std::vector<APLocation> >::iterator found = venueAPs.find(it->first);
			if (found == venueAPs.end() || found->second.empty())
				venueAPs.insert(*it);
		}
	}
};

/* 0x81048430 */
inline std::set<int> buildApTypeSet(int typeMask)
{
	std::set<int> types;
	if ((typeMask & AP_TYPE_NORMAL) != 0)
		types.insert(AP_TYPE_NORMAL);
	if ((typeMask & AP_TYPE_STATIC) != 0)
		types.insert(AP_TYPE_STATIC);
	if ((typeMask & AP_TYPE_VENUE) != 0)
		types.insert(AP_TYPE_VENUE);
	return types;
}

/* 0x81013820 */
void normalizeCells(std::vector<SPI::CellTower> &cells);

/* size 0x7c */
class PositioningFileCollection {
public:
	typedef LRUCache<MAC, CachedAP> APCache;
	typedef LRUCache<MAC, int> BlacklistCache;
	typedef std::multimap<size_t, PositioningFile *, std::greater<size_t> > HitStats;
	typedef std::map<MAC, std::map<int, int> > SearchMap;

	struct FileEntry {
		PositioningFile *file;
		int generation;

		FileEntry(PositioningFile *f, int gen) : file(f), generation(gen) {}
	};

	typedef std::list<FileEntry> FileList;

	/* 0x810121f2 */
	PositioningFileCollection(const Auth &auth, size_t maxOpenFiles);
	/* 0x8101231a */
	~PositioningFileCollection();

	/* 0x81012298 */
	void clear();
	/* 0x810127ee */
	PositioningFile *addFile(int index, const std::string &path);
	/* 0x810128c6 */
	void addFiles(const std::vector<std::string> &paths);
	/* 0x81013706 */
	PositioningFile *findAPs(const std::vector<AP> &aps,
	                         APResults &outResults,
	                         std::vector<PositioningFile *> &outBroken,
	                         bool openOnly,
	                         const std::set<int> &apTypes);
	/* 0x81013a04 */
	PositioningFile *findCells(const std::vector<SPI::CellTower> &cells,
	                           std::vector<CellLocation> &outResults,
	                           std::vector<PositioningFile *> &outBroken);
	/* 0x81013b9a */
	PositioningFile *popBack();
	/* 0x81013c1a */
	void removeFile(PositioningFile *file);
	/* 0x81013d3a */
	bool promoteFile(int index, PositioningFile *file);

	size_t size() const { return _files.size(); }

private:
	/* 0x8101213c */
	void initCachesForType(int apType, size_t cacheSize, size_t blacklistSize);
	/* 0x810123a6 */
	void removeNode(FileList::iterator it);
	/* 0x81012430 */
	bool balanceOpenFiles();
	/* 0x810126dc */
	FileList::iterator findFile(PositioningFile *file);
	/* 0x810126f8 */
	static std::string fileNameOrNull(PositioningFile *file);
	/* 0x81012712 */
	bool ensureFileValid(PositioningFile *file);
	/* 0x810127d6 */
	FileList::iterator nodeAtIndex(int index);
	/* 0x810128f0 */
	static PositioningFile *topFile(const HitStats &stats);
	/* 0x81012900 */
	static size_t topCount(const HitStats &stats);
	/* 0x81012910 */
	static size_t totalCount(const HitStats &stats);
	/* 0x81012954 */
	void logHitStats(size_t totalQueried, const HitStats &stats);
	/* 0x81012a02 */
	void logAPHitStats(const std::map<PositioningFile *, APResults> &resultsByFile,
	                   const std::vector<AP> &aps);
	/* 0x81012a7c */
	void promoteFiles(const HitStats &stats);
	/* 0x81012b28 */
	BlacklistCache *getBlacklist(bool allFiles, int apType);
	/* 0x81012b66 */
	int getGeneration(bool allFiles) const;
	/* 0x81012b72 */
	void addToBlacklist(const SearchMap &remaining, bool allFiles);
	/* 0x81012c00 */
	static void addAPResult(int apType, APResults &results, const APLocation &loc, int32_t venueId);
	/* 0x81012c32 */
	void addToCache(int apType, PositioningFile *file, const APLocation &loc, int32_t venueId);
	/* 0x81012cfa */
	static bool queryFileAP(int apType, PositioningFile *file, const MAC &mac, APLocation &outLoc, int32_t &outVenueId);
	/* 0x81012d52 */
	bool searchFile(FileList::iterator it,
	                SearchMap &remaining,
	                std::map<PositioningFile *, APResults> &resultsByFile,
	                bool allFiles);
	/* 0x81012e7c */
	void searchClosedFile(FileList::iterator it,
	                      SearchMap &remaining,
	                      std::map<PositioningFile *, APResults> &resultsByFile,
	                      std::vector<PositioningFile *> &outBroken);
	/* 0x81012f44 */
	static size_t countUnresolved(const SearchMap &remaining, const std::set<int> &apTypes);
	/* 0x81012f90 */
	void populateBlacklistGens(SearchMap &remaining, bool allFiles);
	/* 0x8101302c */
	void searchClosedFiles(SearchMap &remaining,
	                       std::map<PositioningFile *, APResults> &resultsByFile,
	                       std::vector<PositioningFile *> &outBroken,
	                       std::set<int> apTypes,
	                       const std::vector<AP> &aps);
	/* 0x8101326c */
	void searchOpenFiles(SearchMap &remaining,
	                     std::map<PositioningFile *, APResults> &resultsByFile,
	                     std::vector<PositioningFile *> &outBroken,
	                     std::set<int> apTypes,
	                     const std::vector<AP> &aps);
	/* 0x810133f6 */
	void searchCache(SearchMap &remaining,
	                 std::map<PositioningFile *, APResults> &resultsByFile,
	                 std::set<int> apTypes,
	                 const std::vector<AP> &aps);
	/* 0x81013556 */
	static SearchMap buildSearchMap(const std::vector<AP> &aps, const std::set<int> &apTypes);
	/* 0x81013604 */
	void findAPsInternal(const std::vector<AP> &aps,
	                     std::map<PositioningFile *, APResults> &resultsByFile,
	                     std::vector<PositioningFile *> &outBroken,
	                     bool openOnly,
	                     const std::set<int> &apTypes);
	/* 0x81013caa */
	bool moveToIndex(FileList::iterator it, int index);

	/* 0x81043454 */
	void buildAPHitStats(const std::map<PositioningFile *, APResults> &resultsByFile, HitStats &outStats);
	/* 0x81046b30 */
	void buildCellHitStats(const std::map<PositioningFile *, std::vector<CellLocation> > &resultsByFile,
	                       HitStats &outStats);

	Logger _logger;
	Auth _auth;
	size_t _maxOpenFiles;
	std::map<int, APCache *> _caches;
	std::map<int, BlacklistCache *> _blacklists;
	std::map<int, BlacklistCache *> _allBlacklists;
	int _openGen;
	int _addGen;
	FileList _files;
};

template <>
inline __attribute__((noinline)) LRUCache<MAC, CachedAP, MACEqual>::~LRUCache()
{
}

template <>
inline __attribute__((noinline)) LRUCache<MAC, int, MACEqual>::~LRUCache()
{
}

} /* namespace WPS */

SKYHOOK_INLINE_ALLOC(WPS::PositioningFileCollection::FileEntry)

namespace std {
template <>
inline __attribute__((noinline))
_Tree<_Tmap_traits<WPS::PositioningFile *, WPS::APResults, less<WPS::PositioningFile *>,
	allocator<pair<WPS::PositioningFile *const, WPS::APResults> >, false> >::const_iterator
_Tree<_Tmap_traits<WPS::PositioningFile *, WPS::APResults, less<WPS::PositioningFile *>,
	allocator<pair<WPS::PositioningFile *const, WPS::APResults> >, false> >::begin() const _NOEXCEPT
{
	return const_iterator(this->_Lmost(), this);
}

template <>
inline __attribute__((noinline))
_List_buy<WPS::SPI::CellId, allocator<WPS::SPI::CellId> >::_Nodeptr
_List_buy<WPS::SPI::CellId, allocator<WPS::SPI::CellId> >::_Buynode(
	_Nodeptr next, _Nodeptr prev, const WPS::SPI::CellId &val)
{
	_Nodeptr pnode = this->_Buyheadnode();
	if (next != 0) {
		this->_Nextnode(pnode) = next;
		this->_Prevnode(pnode) = prev;
	}
	if (pnode != 0)
		new (&this->_Myval(pnode)) skyhook_detail::PlacementSlot<WPS::SPI::CellId>(val);
	return pnode;
}
template <>
inline __attribute__((noinline))
auto_ptr<WPS::PositioningFileCollection>::~auto_ptr() _THROW0()
{
	delete this->_Myptr;
}

template <>
inline __attribute__((noinline))
list<WPS::PositioningFileCollection::FileEntry>::~list()
{
	this->_Tidy();
}
} /* namespace std */

#endif /* SKYHOOK_POSITIONING_FILE_COLLECTION_H */
