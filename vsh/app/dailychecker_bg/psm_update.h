#pragma once

#include <std/string>

paf::string psmBuildPackageUrl(const char *titleId, const char *version);
paf::string psmFetchLatestVersion(const char *titleId);
paf::string psmReadCurrentVersion(paf::string path);
int psmGetUpdateInfoUrl(paf::string *outUrl, const char *version, SceUInt32 *flags);
int psmFetchUpdateInfo(const char *url, const char *path);
int psmWriteTextFile(const paf::string &text, const paf::string &path);
