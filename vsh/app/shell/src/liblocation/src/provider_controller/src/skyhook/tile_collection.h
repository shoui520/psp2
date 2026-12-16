#ifndef SKYHOOK_TILE_COLLECTION_H
#define SKYHOOK_TILE_COLLECTION_H

#include "positioning_file_collection.h"
#include "xml_protocol.h"

#include <list>
#include <set>
#include <vector>

namespace WPS {

/* size 0xa0 */
class TileCollection {
public:
	class Listener {
	public:
		virtual void onTileCollectionSizeChanged(size_t newSize) = 0;
	};

	/* 0x8104e4c0 */
	TileCollection(const Auth &auth, size_t maxTotalSize,
		size_t maxOpenFiles, size_t maxFiles)
		: _logger("WPS.API.TileCollection")
		, _maxFiles(maxFiles)
		, _files(auth, maxOpenFiles)
		, _entries()
		, _maxTotalSize(maxTotalSize)
		, _listener(0)
		, _lastReportedSize(static_cast<size_t>(-1))
	{
	}

	/* 0x810268a6 */
	void addTile(int index, const TileDescriptor &tile);
	/* 0x81026c94 */
	const TileDescriptor *findAPs(const std::vector<AP> &aps, APResults &outResults,
		bool openOnly, const std::set<int> &apTypes);
	/* 0x81026cfa */
	const TileDescriptor *findCells(const std::vector<SPI::CellTower> &cells,
		std::vector<CellLocation> &outResults);
	/* 0x81026d50 */
	const TileDescriptor *findOverlapping(const TileId &tileId);
	/* 0x81026dc0 */
	void clear();
	/* 0x81026dca */
	size_t maxTotalSize() const;
	/* 0x81026dd0 */
	void setMaxTotalSize(size_t maxTotalSize);
	/* 0x81026ddc */
	void setListener(Listener *listener);

	size_t totalSize() const;

	struct Entry {
		TileDescriptor tile;
		PositioningFile *file;

		Entry(const TileDescriptor &t, PositioningFile *f)
			: tile(t)
			, file(f)
		{
		}
	};

private:

	typedef std::list<Entry> EntryList;

	struct OverlapMatcher {
		TileId target;

		explicit OverlapMatcher(const TileId &t) : target(t) {}

		bool operator()(const Entry &entry) const
		{
			return entry.tile.overlaps(target);
		}
	};

	/* 0x810265b6 */
	void notifySizeChanged();
	/* 0x810265e0 */
	void deleteTileFile(const TileDescriptor &tile);
	/* 0x81026626 */
	EntryList::iterator removeEntry(EntryList::iterator it);
	/* 0x810266f4 */
	EntryList::iterator popBackEntry();
	/* 0x810267aa */
	bool exceedsQuota(size_t currentSize) const;
	/* 0x810267fa */
	size_t enforceQuota();
	/* 0x81026bda */
	const TileDescriptor *promoteAndGet(PositioningFile *file);
	/* 0x81026c42 */
	void removeBrokenFiles(const std::vector<PositioningFile *> &broken);

	Logger _logger;
	size_t _maxFiles;
	PositioningFileCollection _files;
	EntryList _entries;
	size_t _maxTotalSize;
	Listener *_listener;
	size_t _lastReportedSize;
};

} /* namespace WPS */

SKYHOOK_INLINE_ALLOC(WPS::TileCollection::Entry)

#endif /* SKYHOOK_TILE_COLLECTION_H */
