#include "wps_spi.h"
#include <kernel/iofilemgr.h>
#include <memory>

extern "C" {
int sceLocationIoMkdir(const char *path, int mode);
int sceLocationIoDopen(const char *path);
int sceLocationIoDclose(int dfd);
int sceLocationIoDread(int dfd, SceIoDirent *entry);
int sceLocationIoGetstat(const char *path, SceIoStat *stat);
}

namespace WPS {
namespace SPI {

static const char *s_baseDirectory = "ur0:liblocation/";

/* vtable 0x810810d8 */
class PspDirectory : public Directory {
public:
	PspDirectory()
		: _logger("WPS.SPI.IO.PspDirectory")
		, _dfd(-1)
	{
	}

	/* 0x8103bac4 / 0x8103bb0c */
	__attribute__((noinline))
	virtual ~PspDirectory()
	{
		if (_dfd >= 0) {
			int ret = sceLocationIoDclose(_dfd);
			if (ret < 0)
				_logger.error("sceLocationIoDclose(%d) failed: 0x%x", _dfd, ret);
			_dfd = -1;
		}
	}

	/* 0x8103bc48 */
	virtual bool exists(const std::string &path)
	{
		SceIoStat st;
		return sceLocationIoGetstat(path.c_str(), &st) == 0;
	}

	/* 0x8103bb20 */
	virtual int create(const std::string &path)
	{
		int ret = sceLocationIoMkdir(path.c_str(), 0777);
		if (ret < 0) {
			_logger.error("sceLocationIoMkdir(%s) failed: 0x%x", path.c_str(), ret);
			return -1;
		}
		return 0;
	}

	/* 0x8103bb64 */
	virtual int open(const std::string &path)
	{
		close();
		_dfd = sceLocationIoDopen(path.c_str());
		if (_dfd < 0) {
			_logger.error("sceLocationIoDopen(%s) failed: 0x%x", path.c_str(), _dfd);
			return -1;
		}
		return 0;
	}

	/* 0x8103ba98 */
	virtual void close()
	{
		if (_dfd >= 0) {
			int ret = sceLocationIoDclose(_dfd);
			if (ret < 0)
				_logger.error("sceLocationIoDclose(%d) failed: 0x%x", _dfd, ret);
			_dfd = -1;
		}
	}

	/* 0x8103bbb0 */
	virtual int list(std::list<std::string> &entries)
	{
		entries.clear();
		SceIoDirent dirent;
		unsigned char *raw = (unsigned char *)&dirent;
		for (int i = 0; i < (int)sizeof(dirent); ++i)
			raw[i] = 0;
		dirent.d_private = NULL;
		int ret;
		while ((ret = sceLocationIoDread(_dfd, &dirent)) > 0) {
			if (dirent.d_name[0] != '.')
				entries.push_front(std::string(dirent.d_name));
		}
		if (ret < 0) {
			_logger.error("sceLocationIoDread(%d) failed: 0x%x", _dfd, ret);
			return -1;
		}
		return 0;
	}

private:
	Logger _logger;
	int _dfd;
};

/* 0x8100f7dc */
Directory *Directory::newInstance()
{
	return new PspDirectory();
}

/* 0x8100f920 */
std::string Directory::getDefaultDirectory()
{
	std::auto_ptr<Directory> dir(Directory::newInstance());
	std::string path(s_baseDirectory);
	path.append(".wps/", 5);
	if (!dir->exists(path) && dir->create(path) != 0)
		return std::string("");
	return path;
}

} /* namespace SPI */
} /* namespace WPS */
