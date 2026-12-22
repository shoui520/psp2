/*
 * SceThemeUtil client interface (0x81178de8..0x81179c88 in NPXS10015 CEX).
 */
#ifndef SETTINGS_COMMON_THEME_UTIL_H
#define SETTINGS_COMMON_THEME_UTIL_H

#include <std/string>
#include <std/vector>
#define LSDB_SKIP_KEYS_H
#include <vsh/app/shell/src/livespace_db/livespace_db_internal.h>

int sceThemeUtilInit(void);
int sceThemeUtilTerm(void);
int sceThemeUtilGetList(paf::vector<paf::string> *outList);
int sceThemeUtilGetCurrentTheme(paf::string *outPath);
int sceThemeUtilGetDefaultTheme(paf::string *outPath);
int sceThemeUtilGetInfo(const paf::string &path, LsdbTheme *outTheme);
int sceThemeUtilChange(const paf::string &path);
int sceThemeUtilDelete(const paf::string &path);
int sceThemeUtilMount(const paf::string &path, paf::string *outMountPoint);
int sceThemeUtilUnmount(const paf::string &path);

#endif
