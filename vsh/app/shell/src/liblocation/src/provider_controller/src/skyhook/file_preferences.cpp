#include "wps_spi.h"
#include <map>
#include <memory>

namespace WPS {
namespace SPI {

/* vtable 0x81081490 */
class FilePreferences : public Preferences {
public:
	/* 0x8103c638 */
	FilePreferences()
		: _logger("WPS.SPI.FilePreferences")
		, _entries()
		, _filePath()
	{
	}

	/* 0x8103d03c / 0x8103d078 */
	virtual ~FilePreferences()
	{
		close();
	}

	/* 0x8103d2b0 */
	virtual int open(const std::string &name)
	{
		close();
		std::string dir = Directory::getDefaultDirectory();
		if (dir.empty()) {
			_logger.error("couldn't get directory for preferences");
			return -1;
		}
		_filePath.append(dir).append(name).append(".preferences");
		_logger.debug("using file %s", _filePath.c_str());
		if (load())
			_logger.debug("preferences loaded");
		else
			_logger.warn("couldn't load preferences");
		return 0;
	}

	/* 0x8103cff4 */
	virtual __attribute__((noinline)) void close()
	{
		if (!_filePath.empty()) {
			if (!_entries.empty()) {
				if (save())
					_logger.debug("preferences saved");
				else
					_logger.error("couldn't save preferences");
			}
			_entries.clear();
			_filePath.clear();
		}
	}

	/* 0x8103d388 */
	virtual int set(const std::string &key, const std::string &value)
	{
		if (key.empty())
			return -1;
		_entries[key] = value;
		return 0;
	}

	/* 0x8103d3b0 */
	virtual int get(const std::string &key, std::string &outValue)
	{
		if (key.empty())
			return -1;
		std::map<std::string, std::string>::iterator it = _entries.find(key);
		if (it == _entries.end())
			return -1;
		outValue = it->second;
		return 0;
	}

private:
	/* 0x8103ce90 */
	bool writeString(const std::string &str, File *file)
	{
		size_t written = file->write(str.c_str(), str.size());
		if (written != str.size()) {
			_logger.error("wrote only %zu bytes of %zu", written, str.size());
			return false;
		}
		return true;
	}

	/* 0x8103ced4 */
	bool save()
	{
		std::auto_ptr<File> file(File::newInstance());
		if (file.get() == NULL)
			return false;
		if (file->open(_filePath, 0x1101) != 0) {
			if (_logger.isErrorEnabled())
				_logger.error("couldn't open %s for writing", _filePath.c_str());
			return false;
		}
		for (std::map<std::string, std::string>::iterator it = _entries.begin();
		     it != _entries.end(); ++it) {
			std::string line;
			line.reserve(it->first.size() + it->second.size() + 2);
			line.append(it->first).append("=").append(it->second).append("\n");
			if (!writeString(line, file.get()))
				return false;
		}
		return true;
	}

	/* 0x8103d0b8 */
	static bool readUntil(char delim, std::string &outStr, File *file)
	{
		outStr.reserve(64);
		char ch;
		size_t n;
		while ((n = file->read(&ch, 1)) != 0 && ch != delim && ch != '\0') {
			if (ch != '\r')
				outStr.push_back(ch);
		}
		return n != 0;
	}

	/* 0x8103d12c */
	bool load()
	{
		std::auto_ptr<File> file(File::newInstance());
		if (file.get() == NULL)
			return false;
		if (!file->exists(_filePath)) {
			if (_logger.isDebugEnabled())
				_logger.debug("%s not found", _filePath.c_str());
			return true;
		}
		if (file->size(_filePath) < 0) {
			if (_logger.isErrorEnabled())
				_logger.error("wrong size for %s", _filePath.c_str());
			return false;
		}
		if (file->open(_filePath, 2) != 0) {
			if (_logger.isErrorEnabled())
				_logger.error("couldn't open %s for reading", _filePath.c_str());
			return false;
		}
		for (;;) {
			std::string key;
			std::string value;
			if (!readUntil('=', key, file.get()) || key.empty())
				break;
			if (!readUntil('\n', value, file.get()))
				break;
			_entries[key] = value;
		}
		return true;
	}

	Logger _logger;
	std::map<std::string, std::string> _entries;
	std::string _filePath;
};

/* 0x8100f908 */
Preferences *Preferences::newInstance()
{
	return new FilePreferences();
}

} /* namespace SPI */
} /* namespace WPS */
