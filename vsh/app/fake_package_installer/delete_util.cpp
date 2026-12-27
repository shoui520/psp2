/*
 * fake_package_installer: recursive directory and PSP license removal helpers
 * (0x81002858..0x81003752).
 */
#include <scetypes.h>
#include <datetime/datetime.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <libkernel/libkernel.h>
#include <std/string>
#include "fpkg_common.h"

#define FPKG_DELETE_MAX_PATH		1024
#define FPKG_DELETE_MAX_ENTRIES		128
#define FPKG_DELETE_MAX_DEPTH		512
#define FPKG_DELETE_ENTRY_SIZE		256
#define FPKG_SCE_DIR_EOF		((int)0x80AF5902)
#define FPKG_STAT_IFREG			0x2000

extern int32_t gamedataGetPspLicenseName(const paf::string &path, char *outName);

static bool s_deleteAbort;
static int s_deletePathLen;
static char s_deletePathBuf[FPKG_DELETE_MAX_PATH];

static int RemoveRif(const paf::string &path)
{
	char licName[64];
	paf::LocalFileStat st;

	if (gamedataGetPspLicenseName(path, licName) != 0)
		return 0;

	paf::string rifPath = paf::string("ux0:pspemu/PSP/LICENSE") + "/" + licName;
	if (paf::LocalFile::Getstat(rifPath.c_str(), &st) != 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) LocalFile::RemoveRif : %s is not found.\n",
			      "FPKG", "DELETE", "RemoveRif", 398, rifPath.c_str());
		return 0;
	}
	int ret = paf::LocalFile::RemoveFile(rifPath.c_str());
	if (ret < 0)
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) LocalFile::RemoveRif : %s (0x%08x) .\n",
			      "FPKG", "DELETE", "RemoveRif", 405, rifPath.c_str(), ret);
	return ret;
}

static inline int GetFileNamesUnderDir(const char *dirPath, char *names, int maxCount, int *outCount)
{
	paf::Dir dir;
	paf::DirEnt ent;
	int ret = dir.Open(dirPath);

	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Opendir : %s %08x\n",
			      "FPKG", "DELETE", "Get_FileNames_UnderDir", 109, dirPath, ret);
		*outCount = 0;
		dir.Close();
		return ret;
	}

	int count = 0;
	char *dst = names;
	for (;;) {
		ret = dir.Read(&ent);
		if (ret == FPKG_SCE_DIR_EOF)
			break;
		if (ret < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) dir.Read : %s (0x%08x) .\n",
				      "FPKG", "DELETE", "Get_FileNames_UnderDir", 121,
				      dirPath, ret);
			dir.Close();
			return ret;
		}
		if (ent.type != 0) {
			sce_paf_strncpy(dst, ent.name.c_str(), FPKG_DELETE_ENTRY_SIZE - 1);
			dst[FPKG_DELETE_ENTRY_SIZE - 1] = '\0';
			dst += FPKG_DELETE_ENTRY_SIZE;
			count++;
			if (count == maxCount) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) %d : %d\n",
					      "FPKG", "DELETE", "Get_FileNames_UnderDir", 135,
					      maxCount, count);
				break;
			}
		}
	}
	*outCount = count;
	dir.Close();
	return 0;
}

static int Remove1DirFile(const char *dirPath, char *names, int maxCount)
{
	int baseLen = static_cast<int>(sce_paf_strlen(dirPath));

	for (;;) {
		if (s_deleteAbort) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) __Remove1DirFile Abort\n",
				      "FPKG", "DELETE", "__Remove1DirFile", 290);
			return FPKG_ERROR_ABORTED;
		}

		int count = 0;
		int ret = GetFileNamesUnderDir(dirPath, names, maxCount, &count);
		if (ret < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Get_FileNames_UnderDir : 0x%08x\n",
				      "FPKG", "DELETE", "__Remove1DirFile", 297, ret);
			return ret;
		}
		if (count == 0)
			return 0;

		char fullPath[FPKG_DELETE_MAX_PATH];
		sce_paf_strncpy(fullPath, dirPath, FPKG_DELETE_MAX_PATH);

		const char *entry = names;
		for (int i = 0; i < count; i++, entry += FPKG_DELETE_ENTRY_SIZE) {
			int nameLen = static_cast<int>(sce_paf_strlen(entry));
			if (baseLen + nameLen + 1 > FPKG_DELETE_MAX_PATH) {
				int errLen = static_cast<int>(sce_paf_strlen(entry));
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) file path : %d, %d, %d(%s/%s)\n",
					      "FPKG", "DELETE", "__Remove1DirFile", 311,
					      FPKG_DELETE_MAX_PATH, baseLen, baseLen + errLen + 2,
					      fullPath, entry);
				return FPKG_ERROR_PATH_TOO_LONG;
			}
			size_t curLen = sce_paf_strlen(fullPath);
			if (curLen != FPKG_DELETE_MAX_PATH)
				sce_paf_strncat(fullPath, "/", FPKG_DELETE_MAX_PATH - curLen);
			curLen = sce_paf_strlen(fullPath);
			if (curLen != FPKG_DELETE_MAX_PATH)
				sce_paf_strncat(fullPath, entry, FPKG_DELETE_MAX_PATH - curLen);

			ret = RemoveRif(paf::string(fullPath));
			if (ret < 0) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) LocalFile::RemoveRif : %s (0x%08x) .\n",
					      "FPKG", "DELETE", "__Remove1DirFile", 324,
					      fullPath, ret);
				return ret;
			}
			ret = paf::LocalFile::RemoveFile(fullPath);
			if (ret < 0) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) LocalFile::RemoveFile : %s (0x%08x) .\n",
					      "FPKG", "DELETE", "__Remove1DirFile", 331,
					      fullPath, ret);
				return ret;
			}
			fullPath[baseLen] = '\0';
		}
	}
}

static int PushDir(char *pathBuf, int *pathLen, const char *name, size_t nameLen)
{
	int newLen = *pathLen + static_cast<int>(nameLen) + 1;
	if (newLen > FPKG_DELETE_MAX_PATH) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Push : %d(%d), %d, %s/%s\n",
			      "FPKG", "DELETE", "__PushD", 349,
			      newLen, FPKG_DELETE_MAX_PATH, *pathLen, pathBuf, name);
		return FPKG_ERROR_PATH_TOO_LONG;
	}
	size_t curLen = sce_paf_strlen(pathBuf);
	if (curLen != FPKG_DELETE_MAX_PATH)
		sce_paf_strncat(pathBuf, "/", FPKG_DELETE_MAX_PATH - curLen);
	sce_paf_memcpy(&pathBuf[*pathLen + 1], name, nameLen);
	pathBuf[*pathLen + 1 + nameLen] = '\0';
	*pathLen += static_cast<int>(nameLen) + 1;
	return 0;
}

static void PopDir(char *pathBuf, int *pathLen)
{
	char *slash = sce_paf_strrchr(pathBuf, '/');
	if (slash != NULL) {
		*slash = '\0';
		*pathLen = static_cast<int>(slash - pathBuf);
	} else {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Pop : %d(%d)\n",
			      "FPKG", "DELETE", "__PopD", 369, *pathLen, FPKG_DELETE_MAX_PATH);
	}
}

static inline int FailProcess(int *outError, int ret)
{
	if (outError != NULL)
		*outError = ret;
	return 2;
}

static int RemoveProcess(char *pathBuf, int *pathLen, char *names, int maxCount,
			 int *depth, int *outError)
{
	paf::LocalFileStat st;
	paf::Dir dir;
	paf::DirEnt ent;
	int ret;

	if (outError != NULL)
		*outError = 0;

	ret = Remove1DirFile(pathBuf, names, maxCount);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) __Remove1DirFile : 0x%08x\n",
			      "FPKG", "DELETE", "__RemoveProcess", 175, ret);
		return FailProcess(outError, ret);
	}

	if (dir.Open(pathBuf) < 0) {
		ret = paf::LocalFile::Getstat(pathBuf, &st);
		if (ret < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) LocalFile::Getstat : 0x%08x\n",
				      "FPKG", "DELETE", "__RemoveProcess", 185, ret);
			return FailProcess(outError, ret);
		}
		if ((st.st_mode & FPKG_STAT_IFREG) != 0) {
			ret = paf::LocalFile::RemoveFile(pathBuf);
			if (ret < 0) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) LocalFile::RemoveFile : %s (0x%08x) .\n",
					      "FPKG", "DELETE", "__RemoveProcess", 193,
					      pathBuf, ret);
				return FailProcess(outError, ret);
			}
		}
		if (outError != NULL)
			*outError = 0;
		return 1;
	}

	for (;;) {
		if (s_deleteAbort) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) __RemoveProcess Abort\n",
				      "FPKG", "DELETE", "__RemoveProcess", 205);
			return FailProcess(outError, FPKG_ERROR_ABORTED);
		}
		ret = dir.Read(&ent);
		if (ret == FPKG_SCE_DIR_EOF)
			break;
		if (ret < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) dir.Read : %s (0x%08x) .\n",
				      "FPKG", "DELETE", "__RemoveProcess", 216, pathBuf, ret);
			return FailProcess(outError, ret);
		}
		if (ent.type == 0 &&
		    sce_paf_strncmp(ent.name.c_str(), ".", 2) != 0 &&
		    sce_paf_strncmp(ent.name.c_str(), "..", 3) != 0) {
			dir.Close();
			ret = PushDir(pathBuf, pathLen, ent.name.c_str(), ent.name.size());
			if (ret < 0) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) __PushD : %s, %s\n",
					      "FPKG", "DELETE", "__RemoveProcess", 230,
					      pathBuf, ent.name.c_str());
				return FailProcess(outError, ret);
			}
			(*depth)++;
			if (outError != NULL)
				*outError = 0;
			return 0;
		}
	}

	dir.Close();
	ret = paf::LocalFile::Getstat(pathBuf, &st);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) LocalFile::Getstat : 0x%08x\n",
			      "FPKG", "DELETE", "__RemoveProcess", 245, ret);
		return FailProcess(outError, ret);
	}
	ret = paf::Dir::Remove(pathBuf);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) LocalFile::Remove :  0x%08x : %s\n",
			      "FPKG", "DELETE", "__RemoveProcess", 251, ret, pathBuf);
		return FailProcess(outError, ret);
	}
	(*depth)--;
	PopDir(pathBuf, pathLen);
	if (*depth >= 0) {
		if (outError != NULL)
			*outError = 0;
		return 0;
	}
	if (outError != NULL)
		*outError = ret;
	return 1;
}

int FpkgDeleteDir(const char *path)
{
	s_deleteAbort = false;
	s_deletePathLen = static_cast<int>(sce_paf_strlen(path));
	if (static_cast<unsigned int>(s_deletePathLen) > FPKG_DELETE_MAX_PATH) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) filePath is over : %d, %d\n",
			      "FPKG", "DELETE", "DeleteDir", 427,
			      FPKG_DELETE_MAX_PATH, s_deletePathLen);
		return FPKG_ERROR_INVALID_PARAM;
	}
	sce_paf_strncpy(s_deletePathBuf, path, FPKG_DELETE_MAX_PATH);

	int depth = 0;
	int err = 0;
	char *names = new char[FPKG_DELETE_MAX_ENTRIES * FPKG_DELETE_ENTRY_SIZE];
	if (names == NULL) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) pFileNames is NULL.\n",
			      "FPKG", "DELETE", "DeleteDir", 440);
		return FPKG_ERROR_NO_MEMORY;
	}

	for (;;) {
		if (depth >= FPKG_DELETE_MAX_DEPTH) {
			err = FPKG_ERROR_TOO_DEEP;
			break;
		}
		if (s_deleteAbort) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) DeleteDir Abort\n",
				      "FPKG", "DELETE", "DeleteDir", 448);
			err = FPKG_ERROR_ABORTED;
			break;
		}
		int step = RemoveProcess(s_deletePathBuf, &s_deletePathLen, names,
					 FPKG_DELETE_MAX_ENTRIES, &depth, &err);
		if (step == 1 || step == 2) {
			if (step == 2)
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) __RemoveProcess : 0x%08x\n",
					      "FPKG", "DELETE", "DeleteDir", 457, err);
			break;
		}
	}

	delete[] names;
	return err;
}
