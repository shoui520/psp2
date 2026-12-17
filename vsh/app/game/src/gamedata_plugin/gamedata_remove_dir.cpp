#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/string.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <livespace_db/lsdb_keys.h>

extern int32_t gamedataGetPspLicenseName(const paf::string &path, char *outName);

static bool s_removeDirCanceled = false;
static uint32_t s_removeDirPathLen = 0;
static char s_removeDirPathBuf[1028];

static int32_t removePspLicenseIfNeeded(const paf::string &filePath)
{
	paf::LocalFileStat st;
	char licenseName[64];

	if (gamedataGetPspLicenseName(filePath, licenseName) != 0)
		return 0;

	paf::string licensePath = paf::string("ux0:pspemu/PSP/LICENSE") + "/" + paf::string(licenseName);
	if (paf::LocalFile::Getstat(licensePath.c_str(), &st) != 0)
		return 0;

	int32_t ret = paf::LocalFile::RemoveFile(licensePath.c_str());
	if (ret < 0)
		return ret;
	return ret;
}

static int32_t removeDirStep(char *pathBuf, uint32_t *pathLen, char *nameBuf, uint32_t maxNames,
			     int32_t *depth, int32_t *outErr)
{
	paf::LocalFileStat st;
	paf::Dir dir;
	paf::DirEnt ent;

	if (outErr != NULL)
		*outErr = 0;

	size_t baseLen = sce_paf_strlen(pathBuf);
	int32_t err = 0;

	for (;;) {
		if (s_removeDirCanceled) {
			err = (int32_t)0x80104806;
			break;
		}

		paf::Dir fileDir;
		paf::DirEnt fileEnt;
		uint32_t count = 0;
		int32_t openRet = fileDir.Open(pathBuf);
		if (openRet >= 0) {
			char *dst = nameBuf;
			uint32_t idx = 0;
			for (;;) {
				int32_t r = fileDir.Read(&fileEnt);
				openRet = r;
				if (r == (int32_t)0x80AF5902) {
					openRet = 0;
					count = idx;
					break;
				}
				if (r < 0) {
					count = 0;
					break;
				}
				if (fileEnt.type != paf::DirEnt::Type_Dir) {
					sce_paf_strncpy(dst, fileEnt.name.c_str(), 0xFF);
					dst[255] = '\0';
					++idx;
					dst += 256;
					if (idx == maxNames) {
						openRet = 0;
						count = idx;
						break;
					}
				}
			}
		}
		fileDir.Close();

		if (openRet < 0) {
			err = openRet;
			break;
		}
		if (count == 0) {
			err = 0;
			break;
		}

		char childPath[1028];
		sce_paf_strncpy(childPath, pathBuf, 1024);
		char *cur = nameBuf;
		bool failed = false;
		for (uint32_t i = 0; i < count; ++i) {
			if (baseLen + sce_paf_strlen(cur) + 1 > 1024) {
				err = (int32_t)0x80104805;
				failed = true;
				break;
			}
			if (sce_paf_strlen(childPath) != 1024)
				sce_paf_strncat(childPath, "/", 1024 - sce_paf_strlen(childPath));
			if (sce_paf_strlen(childPath) != 1024)
				sce_paf_strncat(childPath, cur, 1024 - sce_paf_strlen(childPath));

			int32_t licRet = removePspLicenseIfNeeded(paf::string(childPath));
			if (licRet < 0) {
				err = licRet;
				failed = true;
				break;
			}
			int32_t rmRet = paf::LocalFile::RemoveFile(childPath);
			if (rmRet < 0) {
				err = rmRet;
				failed = true;
				break;
			}
			childPath[baseLen] = '\0';
			cur += 256;
		}
		if (failed)
			break;
	}

	if (err >= 0) {
		if (dir.Open(pathBuf) >= 0) {
			for (;;) {
				if (s_removeDirCanceled) {
					err = (int32_t)0x80104806;
					goto fail;
				}
				int32_t r = dir.Read(&ent);
				err = r;
				if (r == (int32_t)0x80AF5902)
					break;
				if (r < 0)
					goto fail;

				if (ent.type == paf::DirEnt::Type_Dir &&
				    sce_paf_strncmp(ent.name.c_str(), ".", 2) != 0 &&
				    sce_paf_strncmp(ent.name.c_str(), "..", 3) != 0) {
					dir.Close();
					uint32_t nameLen = ent.name.size();
					if (*pathLen + nameLen + 1 <= 1024) {
						if (sce_paf_strlen(pathBuf) != 1024)
							sce_paf_strncat(
								pathBuf, "/",
								1024 - sce_paf_strlen(pathBuf));
						sce_paf_memcpy(pathBuf + *pathLen + 1,
							       ent.name.c_str(), nameLen);
						pathBuf[*pathLen + nameLen + 1] = '\0';
						*pathLen += nameLen + 1;
						err = 0;
					} else {
						err = (int32_t)0x80104805;
					}
					if (err >= 0) {
						++(*depth);
						if (outErr != NULL)
							*outErr = 0;
						return 0;
					}
					goto fail;
				}
			}

			dir.Close();
			err = paf::LocalFile::Getstat(pathBuf, &st);
			if (err < 0)
				goto fail;
			err = paf::Dir::Remove(pathBuf);
			if (err < 0)
				goto fail;

			--(*depth);
			char *slash = sce_paf_strrchr(pathBuf, '/');
			if (slash != NULL) {
				*slash = '\0';
				*pathLen = static_cast<uint32_t>(slash - pathBuf);
			}
			if (*depth >= 0) {
				if (outErr != NULL)
					*outErr = 0;
				return 0;
			}
			if (outErr != NULL)
				*outErr = err;
			return 1;
		}

		err = paf::LocalFile::Getstat(pathBuf, &st);
		if (err >= 0 &&
		    ((st.st_mode & 0x2000) == 0 ||
		     (err = paf::LocalFile::RemoveFile(pathBuf)) >= 0)) {
			if (outErr != NULL)
				*outErr = 0;
			return 1;
		}
	}

fail:
	if (outErr != NULL)
		*outErr = err;
	return 2;
}

int32_t gamedataDeletePathRecursive(const char *path)
{
	s_removeDirCanceled = false;
	s_removeDirPathLen = sce_paf_strlen(path);
	if (s_removeDirPathLen > 1024)
		return (int32_t)0x80104800;

	sce_paf_strncpy(s_removeDirPathBuf, path, 1024);
	int32_t depth = 0;
	int32_t err = 0;
	char *nameBuf = new char[0x8000];
	if (nameBuf == NULL)
		return (int32_t)0x80104801;

	for (;;) {
		if (s_removeDirCanceled) {
			err = (int32_t)0x80104806;
			break;
		}
		int32_t step = removeDirStep(s_removeDirPathBuf, &s_removeDirPathLen, nameBuf, 128,
					     &depth, &err);
		if (step == 1 || step == 2)
			break;
		if (depth >= 512) {
			err = (int32_t)0x80104803;
			break;
		}
	}

	delete[] nameBuf;
	return err;
}

void gamedataCancelDeletePath(void)
{
	s_removeDirCanceled = true;
}
