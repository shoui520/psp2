#include <manx/StoragePath.h>
#include <stdlib.h>
#include <unistd.h>
#include <string>

namespace Manx {

namespace StoragePath {

std::string s_systemStorageBaseDir;
std::string s_userStorageBaseDir;
std::string s_appCache;
std::string s_sqlDatabase;
std::string s_iconDatabase;
std::string s_localStorage;
std::string s_cookieStorage;

void setSystemStorageBaseDir(const char *path)
{
	if (path && s_systemStorageBaseDir != path) {
		s_systemStorageBaseDir = path;
		s_appCache.clear();
		s_iconDatabase.clear();
	}
}

void setUserStorageBaseDir(const char *path)
{
	if (path && s_userStorageBaseDir != path) {
		s_userStorageBaseDir = path;
		s_cookieStorage.clear();
		s_localStorage.clear();
		s_sqlDatabase.clear();
	}
}

std::string getStoragePath(std::string &baseDir, const char *subDir)
{
	if (baseDir.empty()) {
		const char *dir = "";
		if (const char *env = getenv("WEBKIT_DATABASE_DIR"))
			dir = env;
		baseDir = dir;
		if (baseDir.empty())
			baseDir = ".";
	}
	if (!subDir)
		return baseDir;
	if (*(baseDir.end() - 1) != '/')
		baseDir += "/";
	return baseDir + subDir;
}

std::string systemStoragePath(const char *subDir)
{
	return getStoragePath(s_systemStorageBaseDir, subDir);
}

const char *appCache()
{
	if (s_appCache.empty())
		s_appCache = systemStoragePath("appcache");
	return s_appCache.c_str();
}

std::string userStoragePath(const char *subDir)
{
	return getStoragePath(s_userStorageBaseDir, subDir);
}

const char *sqlDatabase()
{
	if (s_sqlDatabase.empty())
		s_sqlDatabase = userStoragePath("sql");
	return s_sqlDatabase.c_str();
}

const char *iconDatabase()
{
	if (s_iconDatabase.empty())
		s_iconDatabase = systemStoragePath("icon");
	return s_iconDatabase.c_str();
}

const char *localStorage()
{
	if (s_localStorage.empty())
		s_localStorage = userStoragePath("local");
	return s_localStorage.c_str();
}

const char *cookieStorage()
{
	if (s_cookieStorage.empty())
		s_cookieStorage = userStoragePath(0);
	return s_cookieStorage.c_str();
}

} // namespace StoragePath

} // namespace Manx
