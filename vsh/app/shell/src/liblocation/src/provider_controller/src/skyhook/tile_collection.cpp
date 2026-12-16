#include "tile_collection.h"

#include <algorithm>
#include <memory>

namespace WPS {

/* 0x8102659c */
size_t TileCollection::totalSize() const
{
	size_t total = 0;
	for (EntryList::const_iterator it = _entries.begin(); it != _entries.end(); ++it)
		total += it->tile.size;
	return total;
}

/* 0x810265b6 */
void TileCollection::notifySizeChanged()
{
	if (_listener != 0) {
		size_t current = totalSize();
		if (_lastReportedSize != current) {
			_lastReportedSize = current;
			_listener->onTileCollectionSizeChanged(current);
		}
	}
}

/* 0x810265e0 */
void TileCollection::deleteTileFile(const TileDescriptor &tile)
{
	if (_logger.isDebugEnabled())
		_logger.debug("deleting file %s", tile.url.c_str());
	std::auto_ptr<SPI::File> file(SPI::File::newInstance());
	file->remove(tile.url);
}

/* 0x81026626 */
TileCollection::EntryList::iterator TileCollection::removeEntry(EntryList::iterator it)
{
	if (_logger.isDebugEnabled())
		_logger.debug("removing tile %s from collection...", it->tile.toString().c_str());

	if (it->file != 0) {
		if (_logger.isDebugEnabled())
			_logger.debug("closing tile %s", it->tile.toString().c_str());
		_files.removeFile(it->file);
	}

	deleteTileFile(it->tile);
	EntryList::iterator next = _entries.erase(it);
	notifySizeChanged();
	return next;
}

/* 0x810266f4 */
TileCollection::EntryList::iterator TileCollection::popBackEntry()
{
	PositioningFile *file = _files.popBack();
	if (file == 0) {
		_logger.error("no tile to pop");
		return _entries.end();
	}

	for (EntryList::iterator it = _entries.begin(); it != _entries.end(); ++it) {
		if (it->file == file) {
			if (_logger.isDebugEnabled())
				_logger.debug("closed tile %s", it->tile.tileId.toString().c_str());
			it->file = 0;
			return it;
		}
	}
	return _entries.end();
}

/* 0x810267aa */
bool TileCollection::exceedsQuota(size_t currentSize) const
{
	if (_entries.empty())
		return false;
	if (currentSize <= _maxTotalSize && _entries.size() <= _maxFiles)
		return false;
	if (_entries.size() == 1 && _maxTotalSize != 0 && _maxFiles != 0) {
		if (_logger.isDebugEnabled()) {
			_logger.debug("keeping main tile even though it exceeds quota (%zu/%zuKB)",
				currentSize >> 10, _maxTotalSize >> 10);
		}
		return false;
	}
	return true;
}

/* 0x810267fa */
size_t TileCollection::enforceQuota()
{
	size_t currentSize = totalSize();
	while (exceedsQuota(currentSize)) {
		if (_logger.isDebugEnabled()) {
			_logger.debug("the size of the tiles exceeds quota (%zu/%zuKB)",
				currentSize >> 10, _maxTotalSize >> 10);
		}
		EntryList::iterator it = popBackEntry();
		if (_logger.isDebugEnabled())
			_logger.debug("deleting the LRU tile %s", it->tile.tileId.toString().c_str());
		currentSize -= it->tile.size;
		removeEntry(it);
	}
	return currentSize;
}

/* 0x810268a6 */
void TileCollection::addTile(int index, const TileDescriptor &tile)
{
	EntryList::iterator it;
	it = _entries.begin();
	while (it != _entries.end()) {
		if (tile == it->tile) {
			if (_logger.isDebugEnabled())
				_logger.debug("tile %s already in collection", tile.toString().c_str());
			break;
		}
		if (tile.overlaps(it->tile)) {
			if (tile.tileId.version > it->tile.tileId.version
				|| (tile.tileId.version == it->tile.tileId.version && tile.isParentOf(it->tile))) {
				if (_logger.isDebugEnabled()) {
					_logger.debug("tile %s is replaced by %s",
						it->tile.toString().c_str(),
						tile.toString().c_str());
				}
				it = removeEntry(it);
			} else {
				if (_logger.isDebugEnabled()) {
					_logger.debug("tile %s is replaced by %s",
						tile.toString().c_str(),
						it->tile.toString().c_str());
				}
				deleteTileFile(tile);
				break;
			}
		} else {
			++it;
		}
	}

	if (it == _entries.end()) {
		if (_logger.isDebugEnabled()) {
			_logger.debug("adding tile %s to collection (%zu)",
				tile.toString().c_str(), _entries.size() + 1);
		}
		_entries.push_front(Entry(tile, 0));
		it = _entries.begin();
		it->file = _files.addFile(index, tile.url);
		if (it->file != 0) {
			size_t currentSize = enforceQuota();
			notifySizeChanged();
			if (currentSize != 0) {
				if (_logger.isDebugEnabled()) {
					_logger.debug("added tile %s. %zu tiles / %zu tiles %zuKB / %zuKB",
						tile.toString().c_str(),
						_entries.size(), _maxFiles,
						currentSize >> 10, _maxTotalSize >> 10);
				}
			} else if (_logger.isDebugEnabled()) {
				_logger.debug("max total size of %zuKB and max total files of %zu was too small to add the tile %s",
					_maxTotalSize >> 10, _maxFiles,
					tile.toString().c_str());
			}
		} else {
			if (_logger.isWarnEnabled())
				_logger.warn("failed to open %s, deleting the file...", tile.url.c_str());
			removeEntry(it);
		}
	} else if (!_files.promoteFile(index, it->file)) {
		if (_logger.isWarnEnabled())
			_logger.warn("couldn't promote %s, deleting the file", it->tile.toString().c_str());
		it->file = 0;
		removeEntry(it);
	}
}

/* 0x81026bda */
const TileDescriptor *TileCollection::promoteAndGet(PositioningFile *file)
{
	if (file == 0)
		return 0;
	for (EntryList::iterator it = _entries.begin(); it != _entries.end(); ++it) {
		if (it->file == file) {
			_entries.splice(_entries.begin(), _entries, it);
			return &it->tile;
		}
	}
	return 0;
}

/* 0x81026c42 */
void TileCollection::removeBrokenFiles(const std::vector<PositioningFile *> &broken)
{
	for (std::vector<PositioningFile *>::const_iterator bit = broken.begin();
		bit != broken.end(); ++bit) {
		for (EntryList::iterator it = _entries.begin(); it != _entries.end(); ++it) {
			if (it->file == *bit) {
				it->file = 0;
				removeEntry(it);
				break;
			}
		}
	}
}

/* 0x81026c94 */
const TileDescriptor *TileCollection::findAPs(const std::vector<AP> &aps,
	APResults &outResults, bool openOnly, const std::set<int> &apTypes)
{
	std::vector<PositioningFile *> broken;
	PositioningFile *top = _files.findAPs(aps, outResults, broken, openOnly, apTypes);
	removeBrokenFiles(broken);
	return promoteAndGet(top);
}

/* 0x81026cfa */
const TileDescriptor *TileCollection::findCells(const std::vector<SPI::CellTower> &cells,
	std::vector<CellLocation> &outResults)
{
	std::vector<PositioningFile *> broken;
	PositioningFile *top = _files.findCells(cells, outResults, broken);
	removeBrokenFiles(broken);
	return promoteAndGet(top);
}

/* 0x81026d50 */
const TileDescriptor *TileCollection::findOverlapping(const TileId &tileId)
{
	EntryList::iterator it = std::find_if(_entries.begin(), _entries.end(),
		OverlapMatcher(tileId));
	if (it != _entries.end())
		return &it->tile;
	return 0;
}

/* 0x81026dc0 */
void TileCollection::clear()
{
	_files.clear();
}

/* 0x81026dca */
size_t TileCollection::maxTotalSize() const
{
	return _maxTotalSize;
}

/* 0x81026dd0 */
void TileCollection::setMaxTotalSize(size_t maxTotalSize)
{
	_maxTotalSize = maxTotalSize;
	enforceQuota();
}

/* 0x81026ddc */
void TileCollection::setListener(Listener *listener)
{
	_listener = listener;
}

} /* namespace WPS */
