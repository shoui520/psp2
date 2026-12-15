#ifndef GAIKAI_FILE_UTIL_H
#define GAIKAI_FILE_UTIL_H

#include <kernel.h>
#include <string>

class FileUtil {
public:
	FileUtil();
	~FileUtil();

	SceSSize readFile(const char *path, void **outBuf);
	std::string replaceAll(std::string str, const std::string &from, const std::string &to);
};

#endif
