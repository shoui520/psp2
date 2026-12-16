#include "positioning_file.h"

#include <memory>

namespace WPS {

/* vtable 0x81081d8c, size 0x38 */
class PositioningFileImpl : public PositioningFile {
public:
	/* 0x81046be0 */
	PositioningFileImpl(const Auth &auth, const std::string &path);

	/* 0x81046c60 / 0x81047260 */
	virtual ~PositioningFileImpl() {}

	/* 0x81047024 */
	virtual bool open()
	{
		if (isOpen())
			return true;

		_file.reset(SPI::File::newInstance());
		if (_file.get() == NULL) {
			_logger.error("couldn't instantiate File object");
			return false;
		}

		int fileSize = _file->size(_path);
		if (fileSize == 0) {
			_logger.warn("ignoring empty file %s", _path.c_str());
			_file.reset(NULL);
			return false;
		}
		if (fileSize < 0) {
			_logger.error("size() failed for file %s", _path.c_str());
			_file.reset(NULL);
			return false;
		}

		if (_file->open(_path, 2) != 0) {
			_logger.error("couldn't open %s", _path.c_str());
			_file.reset(NULL);
			return false;
		}

		_view.reset(_file->map(0, static_cast<size_t>(fileSize)));
		if (_view.get() == NULL) {
			_logger.error("couldn't map file %s", _path.c_str());
			_file.reset(NULL);
			return false;
		}

		if (_format.get() != NULL)
			return true;

		return initFormat();
	}

	/* 0x81047148 */
	virtual void close()
	{
		_view.reset(NULL);
		_file.reset(NULL);
	}

	/* 0x81047164 */
	virtual bool isOpen() const
	{
		return _view.get() != NULL;
	}

	/* 0x81047170 */
	virtual bool findAP(const MAC &mac, APLocation &outLoc)
	{
		return _format->findAP(mac, _view.get(), outLoc);
	}

	/* 0x81047184 */
	virtual bool findStaticAP(const MAC &mac, APLocation &outLoc)
	{
		return _format->findStaticAP(mac, _view.get(), outLoc);
	}

	/* 0x81047198 */
	virtual bool findVenueAP(const MAC &mac, APLocation &outLoc, int32_t &outVenueId)
	{
		return _format->findVenueAP(mac, _view.get(), outLoc, outVenueId);
	}

	/* 0x810471b4 */
	virtual bool findCell(const CellId &cell, CellLocation &outLoc)
	{
		return _format->findCell(cell, _view.get(), outLoc);
	}

	/* 0x810471c8 */
	virtual std::string toString() const
	{
		std::string s;
		s.reserve(128);
		s.append(_path);
		s.append(" (");
		s.append(isOpen() ? "open" : "closed");
		s.append(")");
		return s;
	}

private:
	/* 0x81046e1c */
	bool initFormat()
	{
		std::string wps2("WPS2");
		std::string wps3("WPS3");

		if (_view->size() <= wps3.size()) {
			_logger.error("header read failed");
			return false;
		}

		ScopedFileView hdr(_view.get(), 0, wps3.size());
		if (hdr.data() == NULL) {
			_logger.error("header read failed: invalid memory buffer handle");
			return false;
		}

		if (memEqual(hdr.data(), wps2.c_str(), wps2.size())) {
			std::auto_ptr<TileFormatWPS2> fmt(new TileFormatWPS2());
			if (!fmt->init(_view.get(), _auth.realm))
				return false;
			_format.reset(fmt.release());
			return true;
		}

		if (memEqual(hdr.data(), wps3.c_str(), wps3.size())) {
			std::auto_ptr<TileFormatWPS3> fmt(new TileFormatWPS3());
			if (!fmt->init(_view.get(), _auth.realm))
				return false;
			_format.reset(fmt.release());
			return true;
		}

		_logger.error("unsupported format");
		return false;
	}

	Logger _logger;
	const Auth &_auth;
	std::string _path;
	std::auto_ptr<SPI::File> _file;
	std::auto_ptr<SPI::FileView> _view;
	std::auto_ptr<TileFormat> _format;
};

/* 0x81046be0 */
PositioningFileImpl::PositioningFileImpl(const Auth &auth, const std::string &path)
	: _logger("WPS.API.PositioningFileImpl")
	, _auth(auth)
	, _path(path)
	, _file(NULL)
	, _view(NULL)
	, _format(NULL)
{
}

/* 0x81013df0 */
PositioningFile *PositioningFile::create(const Auth &auth, const std::string &path)
{
	return new PositioningFileImpl(auth, path);
}

} /* namespace WPS */
