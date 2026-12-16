#ifndef MANX_STORAGE_PATH_H
#define MANX_STORAGE_PATH_H

namespace Manx {

namespace StoragePath {

void setSystemStorageBaseDir(const char *path);
void setUserStorageBaseDir(const char *path);

const char *appCache();
const char *sqlDatabase();
const char *iconDatabase();
const char *localStorage();
const char *cookieStorage();

} // namespace StoragePath

} // namespace Manx

#endif /* MANX_STORAGE_PATH_H */
