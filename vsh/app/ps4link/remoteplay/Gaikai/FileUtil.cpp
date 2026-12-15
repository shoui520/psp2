#include "FileUtil.h"
#include "heap.h"

#include <iostream>

FileUtil::FileUtil()
{
}

FileUtil::~FileUtil()
{
}

SceSSize FileUtil::readFile(const char *path, void **outBuf)
{
	SceIoStat stat;
	if (sceIoGetstat(path, &stat) < 0) {
		return 0;
	}
	SceSize nbyte = (SceSize)stat.st_size;
	SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
	if (fd < 0) {
		return 0;
	}
	SceSSize bytesRead;
	if (*outBuf != NULL) {
		bytesRead = sceIoRead(fd, *outBuf, nbyte);
	} else {
		void *buf = gk_memalign(256, nbyte);
		*outBuf = buf;
		bytesRead = sceIoRead(fd, buf, nbyte);
	}
	sceIoClose(fd);
	return bytesRead;
}

std::string FileUtil::replaceAll(std::string str, const std::string &from, const std::string &to)
{
	std::string::size_type pos = 0;
	while ((pos = str.find(from, 0)) != std::string::npos) {
		str.replace(pos, from.length(), to);
	}
	return str;
}
