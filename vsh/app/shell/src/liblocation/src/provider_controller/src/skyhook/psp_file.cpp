#include "wps_spi.h"
#include <kernel/iofilemgr.h>

extern "C" {
int sceLocationIoOpen(const char *path, int flags, int mode);
int sceLocationIoClose(int fd);
int sceLocationIoRead(int fd, void *buf, int size);
int sceLocationIoWrite(int fd, const void *buf, int size);
int sceLocationIoRemove(const char *path);
int sceLocationIoGetstat(const char *path, SceIoStat *stat);
int sceLocationIoPread(int fd, void *buf, int size, SceOff offset);
}

namespace WPS {
namespace SPI {

/* vtable 0x81080fb4 */
class PspFileView : public FileView {
public:
	PspFileView(size_t offset, size_t size, int fd)
		: _offset(offset)
		, _size(size)
		, _fd(fd)
	{
	}

	/* 0x8103b6ac / 0x8103b6bc */
	virtual ~PspFileView() {}

	/* 0x8103b6d4 */
	virtual unsigned char *read(size_t offset, size_t len)
	{
		unsigned char *buf = new unsigned char[len];
		size_t total = 0;
		unsigned int retries = 0;
		while (total < len) {
			int n = sceLocationIoPread(_fd, buf + total, (int)(len - total),
				(SceOff)(_offset + offset + total));
			if (n > 0) {
				total += (size_t)n;
			} else if (++retries > 2) {
				delete[] buf;
				return NULL;
			}
		}
		return buf;
	}

	/* 0x8103b748 */
	virtual void release(const unsigned char *buf)
	{
		delete[] buf;
	}

	/* 0x8103b754 */
	virtual size_t size() const
	{
		return _size;
	}

private:
	size_t _offset;
	size_t _size;
	int _fd;
};

/* vtable 0x81080fd0 */
class PspFile : public File {
public:
	/* 0x8103b52c */
	PspFile()
		: _logger("WPS.SPI.IO.PspFile")
		, _fd(-1)
	{
	}

	/* 0x8103b7a0 / 0x8103b80c */
	__attribute__((noinline))
	virtual ~PspFile()
	{
		if (_fd >= 0) {
			sceLocationIoClose(_fd);
			_fd = -1;
			_path = "";
		}
	}

	/* 0x8103ba8c */
	virtual bool isFile(const std::string &path)
	{
		return exists(path);
	}

	/* 0x8103b820 */
	virtual int open(const std::string &path, int mode)
	{
		close();
		int flags = 0;
		if ((mode & 3) == 3)
			flags = 3;
		else if ((mode & 1) != 0)
			flags = 2;
		else if ((mode & 2) != 0)
			flags = 1;
		if ((mode & 0x100) != 0)
			flags |= 0x200;
		if ((mode & 0x2000) != 0)
			flags |= 0x100;
		if ((mode & 0x1000) != 0)
			flags |= 0x400;
		_fd = sceLocationIoOpen(path.c_str(), flags | 0x10000, 6);
		if (_fd < 0) {
			_logger.error("sceLocationIoOpen(%s, 0%o, 0x%x) failed: 0x%x",
				path.c_str(), flags, 6, _fd);
			return -1;
		}
		_path = path;
		return 0;
	}

	/* 0x8103b758 */
	virtual void close()
	{
		if (_fd >= 0) {
			sceLocationIoClose(_fd);
			_fd = -1;
			_path = "";
		}
	}

	/* 0x8103b8e4 */
	virtual size_t read(void *buf, size_t len)
	{
		int ret = sceLocationIoRead(_fd, buf, (int)len);
		if (ret < 0) {
			_logger.error("sceLocationIoRead(%s, %d) failed: 0x%x",
				_path.c_str(), (int)len, ret);
			return 0;
		}
		return (size_t)ret;
	}

	/* 0x8103b920 */
	virtual size_t write(const void *buf, size_t len)
	{
		int ret = sceLocationIoWrite(_fd, buf, (int)len);
		if (ret < 0) {
			_logger.error("sceLocationIoWrite(%s, %d) failed: 0x%x",
				_path.c_str(), (int)len, ret);
			return 0;
		}
		return (size_t)ret;
	}

	/* 0x8103b95c */
	virtual FileView *map(size_t offset, size_t len)
	{
		if (len == 0)
			return NULL;
		return new PspFileView(offset, len, _fd);
	}

	/* 0x8103ba4c */
	virtual int remove(const std::string &path)
	{
		int ret = sceLocationIoRemove(path.c_str());
		if (ret < 0) {
			_logger.error("sceLocationIoRemove(%s) failed: 0x%x", path.c_str(), ret);
			return -1;
		}
		return 0;
	}

	/* 0x8103b994 */
	virtual int size(const std::string &path)
	{
		SceIoStat st;
		if (sceLocationIoGetstat(path.c_str(), &st) < 0)
			return -1;
		if (st.st_size > 0x7fffffff) {
			_logger.error("%s size() too big", path.c_str());
			return -1;
		}
		return (int)st.st_size;
	}

	/* 0x8103ba10 */
	virtual bool exists(const std::string &path)
	{
		SceIoStat st;
		return sceLocationIoGetstat(path.c_str(), &st) == 0;
	}

private:
	Logger _logger;
	int _fd;
	std::string _path;
};

/* 0x8100f7c4 */
File *File::newInstance()
{
	return new PspFile();
}

} /* namespace SPI */
} /* namespace WPS */
