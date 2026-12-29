#include "gamedata_plugin.h"

#include <string.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <common/string_util.h>
#include <common/shared_ptr.h>
#include <datetime/datetime.h>
#include <file/localfile.h>
#include <framework.h>
#include <kernel/iofilemgr.h>
#include <livespace_db/appinfo_sclient_g.h>
#ifndef GAMEDATA_NO_ADDCONT_QUERY
#include <livespace_db/lsdb_keys.h>
#endif

struct SfoHandle;

extern int sfoOpen(const void *sfo, SceSize size, SfoHandle **handle);
extern int sfoClose(SfoHandle *handle);
extern int sfoFindParam(SfoHandle *handle, const char *key, void **param);
extern int sfoGetParamInfo(SfoHandle *handle, void *param, const char **key, SceSize *length,
			   SceSize *maxLength);
extern int sfoGetParamValue(SfoHandle *handle, void *param, const void **value);
extern int sfoCreate(SfoHandle **handle);
extern int sfoAddParam(SfoHandle *handle, const char *key, const void *value, SceUInt16 format,
		       SceSize length, SceSize maxLength);
extern int sfoGetSize(SfoHandle *handle, SceSize *size);
extern int sfoWrite(void *buf, SceSize size, SfoHandle *handle);

struct SfoParamWriteSpec {
	char key[0x20];
	const void *value;
	uint16_t format;
	uint16_t pad;
	uint32_t length;
	uint32_t maxLength;
};
typedef char SfoParamWriteSpecSize[sizeof(SfoParamWriteSpec) == 0x30 ? 1 : -1];

struct SfoBuiltImage {
	void *buf;
	uint32_t size;
	SfoHandle *handle;
};

struct PbpHeader {
	uint8_t magic[4];
	uint32_t version;
	uint32_t sfoOffset;
	uint32_t icon0Offset;
	uint32_t icon1Offset;
	uint32_t pic0Offset;
	uint32_t pic1Offset;
	uint32_t snd0Offset;
	uint32_t dataPspOffset;
	uint32_t dataPsarOffset;
};
typedef char PbpHeaderSize[sizeof(PbpHeader) == 0x28 ? 1 : -1];

static const char *const kLocalizedTitleKeys[20] = {
	"TITLE_00", "TITLE_01", "TITLE_02", "TITLE_03", "TITLE_04",
	"TITLE_05", "TITLE_06", "TITLE_07", "TITLE_08", "TITLE_09",
	"TITLE_10", "TITLE_11", "TITLE_12", "TITLE_13", "TITLE_14",
	"TITLE_15", "TITLE_16", "TITLE_17", "TITLE_18", "TITLE_19",
};

#ifndef GAMEDATA_NO_ADDCONT_QUERY
static uint32_t s_addcontDirKeys[8] = {
	LsdbKeyHash("INSTALL_DIR_ADDCONT"),
	LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_1"),
	LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_2"),
	LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_3"),
	LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_4"),
	LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_5"),
	LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_6"),
	LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_7"),
};
#endif

static inline int32_t findSfoString(SfoHandle *handle, const char *key, uint32_t minLen,
				    const char **outStr)
{
	void *param = NULL;
	const char *keyPtr = key;
	int32_t ret = sfoFindParam(handle, key, &param);
	if (ret != 0)
		return ret;

	SceSize len = 0;
	SceSize maxLen = 0;
	ret = sfoGetParamInfo(handle, param, &keyPtr, &len, &maxLen);
	if (ret != 0)
		return ret;
	if (maxLen < len)
		return -4;
	if (len < minLen)
		return -4;

	const void *val = NULL;
	ret = sfoGetParamValue(handle, param, &val);
	if (ret != 0)
		return ret;
	*outStr = static_cast<const char *>(val);
	return 0;
}

static inline int32_t findSfoInt(SfoHandle *handle, const char *key, const int32_t **outVal)
{
	void *param = NULL;
	const char *keyPtr = key;
	int32_t ret = sfoFindParam(handle, key, &param);
	if (ret != 0)
		return ret;

	SceSize len = 0;
	SceSize maxLen = 0;
	ret = sfoGetParamInfo(handle, param, &keyPtr, &len, &maxLen);
	if (ret != 0)
		return ret;
	if (maxLen < len)
		return -4;
	if (len < 4)
		return -4;

	const void *val = NULL;
	ret = sfoGetParamValue(handle, param, &val);
	if (ret != 0)
		return ret;
	*outVal = static_cast<const int32_t *>(val);
	return 0;
}

static __attribute__((noinline)) int32_t countUtf8CodePoints(const uint8_t *str)
{
	int32_t count = 0;
	for (;; ++count) {
		uint32_t ch = *str;
		const uint8_t *next = str + 1;
		if (ch >= 0x80u) {
			if (ch >= 0xC2u && ch <= 0xF4u) {
				const uint8_t *p = str + 2;
				uint32_t acc = ch & 0x3Fu;
				for (uint32_t limit = 0x800u;; limit *= 32u) {
					uint8_t cont = *next;
					next = p;
					ch = (cont & 0x3Fu) | (acc << 6);
					if (ch < limit)
						break;
					++p;
					acc = ch & (limit - 1u);
				}
			} else {
				ch = 0;
			}
		}
		str = next;
		if (ch == 0)
			break;
	}
	return count;
}

static __attribute__((noinline)) int32_t convertUtf8ToUtf16(uint16_t *out, uint32_t outBytes,
							    const uint8_t *src)
{
	if (outBytes < 2u)
		return 0;

	uint32_t remain = outBytes - 2u;
	uint16_t *dst = out;
	int32_t count = 0;
	for (;; ++count) {
		uint32_t cp = *src;
		const uint8_t *next = src + 1;
		if (cp >= 0x80u) {
			if (cp >= 0xC2u && cp <= 0xF4u) {
				const uint8_t *p = src + 2;
				uint32_t acc = cp & 0x3Fu;
				for (uint32_t limit = 0x800u;; limit *= 32u) {
					uint8_t cont = *next;
					next = p;
					cp = (cont & 0x3Fu) | (acc << 6);
					if (cp < limit)
						break;
					++p;
					acc = cp & (limit - 1u);
				}
			} else {
				cp = 0;
			}
		}
		src = next;
		if (cp == 0)
			break;

		uint16_t units[2];
		uint32_t unitCount;
		if (cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)) {
			units[0] = 0;
			unitCount = 1;
		} else if (cp <= 0xFFFFu) {
			units[0] = static_cast<uint16_t>(cp);
			unitCount = 1;
		} else {
			uint32_t adj = cp - 0x10000u;
			units[0] = static_cast<uint16_t>((adj >> 10) + 0xD800u);
			units[1] = static_cast<uint16_t>((adj & 0x3FFu) + 0xDC00u);
			unitCount = 2;
		}

		uint32_t needBytes = unitCount * 2u;
		if (remain < needBytes)
			break;
		remain -= needBytes;
		for (uint32_t i = 0; i < unitCount; ++i)
			*dst++ = units[i];
	}
	*dst = 0;
	return count;
}

static __attribute__((noinline)) int32_t sanitizeUtf8StringImpl(const paf::string &in,
								paf::string *out)
{
	uint32_t bufBytes = static_cast<uint32_t>(
		(countUtf8CodePoints(reinterpret_cast<const uint8_t *>(in.c_str())) + 1) * 2);
	uint16_t *tmp = new uint16_t[bufBytes / 2u];
	if (tmp == NULL)
		return -1;
	convertUtf8ToUtf16(tmp, bufBytes, reinterpret_cast<const uint8_t *>(in.c_str()));
	int32_t ret = paf::common::Utf16ToUtf8(reinterpret_cast<const wchar_t *>(tmp), out);
	delete[] tmp;
	return (ret >= 0) ? 0 : ret;
}

static __attribute__((noinline)) int32_t validateDirName(const char *name)
{
	uint32_t len = 0;
	const char *p = name;
	do {
		if (*p == '\0')
			break;
		++len;
		++p;
	} while (len < 0x20u);

	if (sce_paf_strncmp(name, "_", 1) == 0 || len == 0 || len >= 0x20u)
		return -4;

	for (uint32_t i = 0; i < len; ++i) {
		int32_t c = static_cast<signed char>(name[i]);
		if ((c < 0x20 && c > 0x7E) || c == '\\' || c == '/' || c == ':' || c == '*' ||
		    c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
			return -4;
		}
	}
	return 0;
}

static __attribute__((noinline)) int32_t validatePspFileNameImpl(const char *name)
{
	int32_t total = 0;
	int32_t baseLen = 0;
	int32_t extLen = -1;
	int32_t sawDot = 0;
	const char *p = name;
	do {
		int32_t c = static_cast<signed char>(*p);
		if (c == '\0')
			break;
		if ((c < 'A' || c > 'Z') && (c < '0' || c > '9') &&
		    c != '-' && c != '_' && c != '.') {
			return -1;
		}
		if (c == '.') {
			sawDot = 1;
			++extLen;
		} else if (sawDot != 0) {
			++extLen;
		} else {
			++baseLen;
		}
		++total;
		++p;
	} while (total < 12);

	if (total != 0 && (total != 12 || name[12] == '\0') && baseLen <= 8 && extLen <= 3)
		return 0;
	return -1;
}

static __attribute__((noinline)) int32_t readLocalFileAll(const char *path, void *buf,
							  uint32_t maxSize, int32_t *outSize)
{
	int32_t err = 0;
	paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(path, 1, 0, &err);
	if (file.get() == NULL)
		return err;

	int32_t readBytes = file->Read(buf, maxSize);
	err = readBytes;
	if (readBytes < 0) {
		file->Close();
		return err;
	}

	int32_t closeRet = file->Close();
	err = closeRet;
	if (closeRet < 0)
		return closeRet;

	if (outSize != NULL)
		*outSize = readBytes;
	return 0;
}

static __attribute__((noinline)) int32_t writeLocalFileAll(const char *path, const void *buf,
							   uint32_t size)
{
	int32_t err = 0;
	paf::common::SharedPtr<paf::File> file =
		paf::LocalFile::Open(path, 0x602, 0x186, &err);
	if (err != 0)
		return err;

	int32_t written = file->Write(buf, size);
	file->Close();
	if (written == static_cast<int32_t>(size))
		return 0;
	return err;
}

static __attribute__((noinline)) int32_t buildSfoImage(SfoBuiltImage *out,
						       const SfoParamWriteSpec *specs,
						       int32_t writeBuf)
{
	SfoHandle *handle = NULL;
	SceSize size = 0;
	bool ok = (sfoCreate(&handle) >= 0);

	while (ok && specs->key[0] != '\0') {
		if (specs->value != NULL) {
			if (sfoAddParam(handle, specs->key, specs->value, specs->format,
					specs->length, specs->maxLength) != 0) {
				ok = false;
				break;
			}
		}
		++specs;
	}

	if (ok && sfoGetSize(handle, &size) != 0)
		ok = false;

	if (ok) {
		out->size = size;
		if (writeBuf == 0) {
			sfoClose(handle);
			return 0;
		}

		out->buf = sce_paf_malloc((size + 15u) & ~15u);
		if (out->buf == NULL ||
		    sfoWrite(out->buf, (out->size + 15u) & ~15u, handle) != 0) {
			ok = false;
		} else {
			sfoClose(handle);
			out->handle = NULL;
			if (sfoOpen(out->buf, out->size, &out->handle) == 0)
				return 0;
			ok = false;
		}
	}

	sfoClose(handle);
	if (out->buf != NULL)
		sce_paf_free(out->buf);
	return -1;
}

static __attribute__((noinline)) int32_t writeSfoFileImpl(const char *path,
							  const SfoParamWriteSpec *specs)
{
	SfoBuiltImage img;
	int32_t ret = buildSfoImage(&img, specs, 0);
	if (ret != 0)
		return ret;
	ret = buildSfoImage(&img, specs, 1);
	if (ret != 0)
		return ret;

	int32_t writeRet = writeLocalFileAll(path, img.buf, img.size);
	sfoClose(img.handle);
	sce_paf_free(img.buf);
	return (writeRet != 0) ? writeRet : 0;
}

static __attribute__((noinline)) int32_t calcSaveDataDirSizeImpl(const char *dirPath,
								 uint64_t *outSize,
								 uint64_t *unused,
								 uint32_t *outFileCount,
								 int32_t (*cancelCb)(void *),
								 void *cancelArg)
{
	(void)unused;
	*outFileCount = 0;
	*outSize = 0;

	struct DirScanState {
		SceIoDirent dirent;
		int64_t blockSize;
		SceUID fd;
	};
	DirScanState scan;
	scan.fd = sceIoDopen(dirPath);
	if (scan.fd < 0)
		return scan.fd;

	scan.blockSize = 0x8000;
	uint32_t extraDivisor = static_cast<uint32_t>(scan.blockSize / 32);
	while (sceIoDread(scan.fd, &scan.dirent) > 0) {
		if ((scan.dirent.d_stat.st_mode & 0x1000) == 0) {
			if (cancelCb != NULL && cancelCb(cancelArg) != 0)
				break;
			uint64_t currentSize = *outSize;
			int64_t blocks = (scan.dirent.d_stat.st_size + 0x7FFF) / scan.blockSize;
			++(*outFileCount);
			*outSize = currentSize + static_cast<uint64_t>(blocks);
		}
	}

	uint32_t extra = (*outFileCount + 1u) / extraDivisor;
	uint32_t extraPlusOne = extra + 1u;
	int64_t finalBlockSize = *static_cast<volatile int64_t *>(&scan.blockSize);
	*outSize = (*outSize + extraPlusOne) * static_cast<uint64_t>(finalBlockSize);
	sceIoDclose(*static_cast<volatile SceUID *>(&scan.fd));
	return 0;
}

static __attribute__((noinline)) int32_t parsePspSaveDataSfo(const char *dirName, SfoHandle **sfo,
							     LocalSfoParamData *out)
{
	const char *val = NULL;
	int32_t ret = findSfoString(*sfo, "SAVEDATA_DIRECTORY", 1, &val);
	if (ret < 0)
		return ret;
	if (sce_paf_strcmp(dirName, val) != 0)
		return -4;

	val = NULL;
	ret = findSfoString(*sfo, "CATEGORY", 2, &val);
	if (ret < 0)
		return ret;
	sce_paf_strncpy(out->category, val, 4);
	if (val[0] != 'M' || val[1] != 'S')
		return -4;

	val = NULL;
	ret = findSfoString(*sfo, "TITLE", 1, &val);
	if (ret < 0)
		return ret;
	{
		paf::string inStr(val);
		paf::string clean;
		sanitizeUtf8StringImpl(inStr, &clean);
		sce_paf_strncpy(out->title, clean.c_str(), sizeof(out->title));
	}

	val = NULL;
	if (findSfoString(*sfo, "SAVEDATA_TITLE", 1, &val) >= 0) {
		paf::string inStr(val);
		paf::string clean;
		sanitizeUtf8StringImpl(inStr, &clean);
		sce_paf_strncpy(out->savedataTitle, clean.c_str(), sizeof(out->savedataTitle));
	} else {
		paf::string inStr;
		paf::string clean;
		sanitizeUtf8StringImpl(inStr, &clean);
		sce_paf_strncpy(out->savedataTitle, clean.c_str(), sizeof(out->savedataTitle));
	}

	val = NULL;
	if (findSfoString(*sfo, "SAVEDATA_DETAIL", 1, &val) >= 0) {
		paf::string inStr(val);
		paf::string clean;
		sanitizeUtf8StringImpl(inStr, &clean);
		sce_paf_strncpy(out->savedataDetail, clean.c_str(), sizeof(out->savedataDetail));
	} else {
		paf::string inStr;
		paf::string clean;
		sanitizeUtf8StringImpl(inStr, &clean);
		sce_paf_strncpy(out->savedataDetail, clean.c_str(), sizeof(out->savedataDetail));
	}
	return 0;
}

static __attribute__((noinline)) int32_t parsePspGameSfo(const char *dirName, SfoHandle **sfo,
							 LocalSfoParamData *out)
{
	(void)dirName;
	const char *strVal = NULL;
	const int32_t *intVal = NULL;

	int32_t ret = findSfoString(*sfo, "CATEGORY", 2, &strVal);
	if (ret < 0)
		return ret;
	sce_paf_strncpy(out->category, strVal, 4);

	intVal = NULL;
	ret = findSfoInt(*sfo, "PARENTAL_LEVEL", &intVal);
	if (ret < 0)
		return ret;
	if (intVal != NULL) {
		int32_t level = *intVal;
		if (level < 0 && level > 11)
			return -4;
		out->parentalLevel = level;
	}

	intVal = NULL;
	ret = findSfoInt(*sfo, "ATTRIBUTE", &intVal);
	if (ret >= 0) {
		out->attribute = static_cast<uint32_t>(*intVal);
	} else {
		if (ret != static_cast<int32_t>(0x80105A05u))
			return ret;
		out->attribute = 0;
	}

	strVal = NULL;
	ret = findSfoString(*sfo, "TITLE", 1, &strVal);
	if (ret < 0)
		return ret;
	{
		paf::string inStr(strVal);
		paf::string clean;
		sanitizeUtf8StringImpl(inStr, &clean);
		sce_paf_strncpy(out->title, clean.c_str(), sizeof(out->title));
	}

	strVal = NULL;
	if (findSfoString(*sfo, "PBOOT_TITLE", 1, &strVal) >= 0) {
		sce_paf_strncpy(out->title, strVal, sizeof(out->title));
	}

	strVal = NULL;
	ret = findSfoString(*sfo, "GAMEDATA_ID", 1, &strVal);
	if (ret >= 0) {
		sce_paf_strncpy(out->gamedataId, strVal, sizeof(out->gamedataId));
	} else {
		if (ret != static_cast<int32_t>(0x80105A05u))
			return ret;
		out->gamedataId[0] = '\0';
	}

	strVal = NULL;
	ret = findSfoString(*sfo, "APP_VER", 6, &strVal);
	if (ret >= 0) {
		sce_paf_strncpy(out->appVer, strVal, sizeof(out->appVer));
	} else {
		if (ret != static_cast<int32_t>(0x80105A05u))
			return ret;
		out->appVer[0] = '\0';
	}
	return 0;
}

static __attribute__((noinline)) int32_t parseAddcontSfo(const char *dirName, SfoHandle **sfo,
							 LocalSfoParamData *out)
{
	(void)dirName;
	uint32_t lang = static_cast<uint32_t>(paf::Framework::Instance()->GetLocale());
	const char *strVal = NULL;

	int32_t ret = findSfoString(*sfo, "CATEGORY", 2, &strVal);
	if (ret < 0)
		return ret;
	sce_paf_strncpy(out->category, strVal, 4);
	if (strVal[0] != 'a' || strVal[1] != 'c')
		return -4;

	if (lang >= 20u) {
		out->title[0] = '\0';
	} else {
		strVal = NULL;
		ret = findSfoString(*sfo, kLocalizedTitleKeys[lang], 1, &strVal);
		if (ret >= 0) {
			sce_paf_strncpy(out->title, strVal, sizeof(out->title));
		} else {
			if (ret != static_cast<int32_t>(0x80105A05u))
				return ret;
			out->title[0] = '\0';
		}
	}

	if (out->title[0] == '\0') {
		strVal = NULL;
		ret = findSfoString(*sfo, "TITLE", 1, &strVal);
		if (ret < 0)
			return ret;
		sce_paf_strncpy(out->title, strVal, sizeof(out->title));
	}
	return 0;
}

static __attribute__((noinline)) int32_t parseVitaAppSfo(const char *dirName, SfoHandle **sfo,
							 LocalSfoParamData *out)
{
	(void)dirName;
	static const char *const kAddcontKeys[8] = {
		"INSTALL_DIR_ADDCONT",
		"INSTALL_DIR_ADDCONT_ADD_1",
		"INSTALL_DIR_ADDCONT_ADD_2",
		"INSTALL_DIR_ADDCONT_ADD_3",
		"INSTALL_DIR_ADDCONT_ADD_4",
		"INSTALL_DIR_ADDCONT_ADD_5",
		"INSTALL_DIR_ADDCONT_ADD_6",
		"INSTALL_DIR_ADDCONT_ADD_7",
	};

	uint32_t lang = static_cast<uint32_t>(paf::Framework::Instance()->GetLocale());
	const char *strVal = NULL;
	const int32_t *intVal = NULL;

	int32_t ret = findSfoString(*sfo, "CATEGORY", 2, &strVal);
	if (ret < 0)
		return ret;
	sce_paf_strncpy(out->category, strVal, 4);

	if (lang >= 20u) {
		out->title[0] = '\0';
	} else {
		strVal = NULL;
		ret = findSfoString(*sfo, kLocalizedTitleKeys[lang], 1, &strVal);
		if (ret >= 0) {
			sce_paf_strncpy(out->title, strVal, sizeof(out->title));
		} else {
			if (ret != static_cast<int32_t>(0x80105A05u))
				return ret;
			out->title[0] = '\0';
		}
	}

	if (out->title[0] == '\0') {
		strVal = NULL;
		ret = findSfoString(*sfo, "TITLE", 1, &strVal);
		if (ret < 0)
			return ret;
		sce_paf_strncpy(out->title, strVal, sizeof(out->title));
	}

	strVal = NULL;
	ret = findSfoString(*sfo, "INSTALL_DIR_SAVEDATA", 1, &strVal);
	if (ret >= 0) {
		sce_paf_strncpy(out->installDirSavedata, strVal, sizeof(out->installDirSavedata));
	} else {
		if (ret != static_cast<int32_t>(0x80105A05u))
			return ret;
		out->installDirSavedata[0] = '\0';
	}

	if (out->installDirSavedata[0] == '\0') {
		strVal = NULL;
		ret = findSfoString(*sfo, "TITLE_ID", 10, &strVal);
		if (ret < 0)
			return ret;
		sce_paf_strncpy(out->installDirSavedata, strVal, sizeof(out->installDirSavedata));
	}

	for (int32_t i = 0; i < 8; ++i) {
		strVal = NULL;
		ret = findSfoString(*sfo, kAddcontKeys[i], 1, &strVal);
		if (ret >= 0) {
			sce_paf_strncpy(out->installDirAddcont[i], strVal,
					sizeof(out->installDirAddcont[i]));
		} else {
			if (ret != static_cast<int32_t>(0x80105A05u))
				return ret;
			out->installDirAddcont[i][0] = '\0';
		}
	}

	if (out->installDirAddcont[0][0] == '\0') {
		strVal = NULL;
		ret = findSfoString(*sfo, "TITLE_ID", 10, &strVal);
		if (ret < 0)
			return ret;
		sce_paf_strncpy(out->installDirAddcont[0], strVal,
				sizeof(out->installDirAddcont[0]));
	}

	intVal = NULL;
	ret = findSfoInt(*sfo, "PARENTAL_LEVEL", &intVal);
	if (ret >= 0 && (*intVal >= 0 || *intVal <= 11)) {
		out->parentalLevel = *intVal;
	} else {
		out->parentalLevel = 0;
	}
	return 0;
}

static __attribute__((noinline)) int32_t readAndParseSfoFile(const char *dirName,
							     const char *sfoPath,
							     int32_t parseType, void *buf,
							     uint32_t bufSize,
							     LocalSfoParamData *out)
{
	int32_t readSize = 0;
	if (sfoPath == NULL || buf == NULL)
		return -3;
	if (parseType == 0 && bufSize < 0x1330u)
		return -3;

	int32_t ret = readLocalFileAll(sfoPath, buf, bufSize, &readSize);
	if (ret < 0)
		return ret;

	SfoHandle *handle = NULL;
	ret = sfoOpen(buf, static_cast<SceSize>(readSize), &handle);
	if (ret < 0)
		return ret;

	switch (parseType) {
	case 0:
		ret = parsePspSaveDataSfo(dirName, &handle, out);
		break;
	case 1:
		ret = parsePspGameSfo(dirName, &handle, out);
		break;
	case 2:
		ret = parseAddcontSfo(dirName, &handle, out);
		break;
	case 3:
		ret = parseVitaAppSfo(dirName, &handle, out);
		break;
	default:
		break;
	}
	if (ret < 0)
		return ret;

	sfoClose(handle);
	return 0;
}

static __attribute__((noinline)) int32_t parseSfoBuffer(const char *dirName, int32_t parseType,
							const void *buf, uint32_t bufSize,
							LocalSfoParamData *out)
{
	if (buf == NULL)
		return -3;

	SfoHandle *handle = NULL;
	int32_t ret = sfoOpen(buf, bufSize, &handle);
	if (ret < 0)
		return ret;

	switch (parseType) {
	case 0:
		ret = parsePspSaveDataSfo(dirName, &handle, out);
		break;
	case 1:
		ret = parsePspGameSfo(dirName, &handle, out);
		break;
	case 2:
		ret = parseAddcontSfo(dirName, &handle, out);
		break;
	case 3:
		ret = parseVitaAppSfo(dirName, &handle, out);
		break;
	default:
		break;
	}
	if (ret < 0)
		return ret;

	sfoClose(handle);
	return 0;
}

static __attribute__((noinline)) int32_t readPbpFile(const char *dirPath, void *sfoBuf,
						     uint32_t sfoBufSize, int32_t *outSfoSize,
						     void *iconBuf, uint32_t iconBufSize,
						     uint32_t *outIconSize)
{
	paf::LocalFileStat st;
	char pbpPath[1024];

	sce_paf_snprintf(pbpPath, sizeof(pbpPath) - 1, "%s/EBOOT.PBP", dirPath);
	int32_t statRet = paf::LocalFile::Getstat(pbpPath, &st);
	if (statRet < 0) {
		sce_paf_snprintf(pbpPath, sizeof(pbpPath) - 1, "%s/PARAM.PBP", dirPath);
		statRet = paf::LocalFile::Getstat(pbpPath, &st);
		if (statRet < 0) {
			sce_paf_snprintf(pbpPath, sizeof(pbpPath) - 1, "%s/PBOOT.PBP", dirPath);
			statRet = paf::LocalFile::Getstat(pbpPath, &st);
			if (statRet < 0)
				return statRet;
		}
	}

	int32_t err = 0;
	paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(pbpPath, 1, 0, &err);
	if (file.get() == NULL)
		return err;

	PbpHeader hdr;
	int32_t hdrRead = file->Read(&hdr, sizeof(hdr));
	if (hdrRead < 0) {
		file->Close();
		return hdrRead;
	}
	if (hdrRead != static_cast<int32_t>(sizeof(hdr)) ||
	    hdr.magic[0] != 0 || hdr.magic[1] != 'P' || hdr.magic[2] != 'B' || hdr.magic[3] != 'P' ||
	    hdr.icon0Offset < hdr.sfoOffset || hdr.icon1Offset < hdr.icon0Offset) {
		file->Close();
		return -4;
	}

	uint32_t sfoSize = hdr.icon0Offset - hdr.sfoOffset;
	if (sfoBufSize < sfoSize) {
		file->Close();
		return -4;
	}

	int32_t sfoRead = file->Read(sfoBuf, sfoSize);
	if (sfoRead < 0) {
		file->Close();
		return sfoRead;
	}
	if (static_cast<uint32_t>(sfoRead) != sfoSize) {
		file->Close();
		return -4;
	}

	*outSfoSize = sfoRead;
	uint32_t iconSize = hdr.icon1Offset - hdr.icon0Offset;
	*outIconSize = iconSize;
	if (iconSize != 0 && iconBuf != NULL && iconBufSize >= iconSize) {
		int32_t iconRead = file->Read(iconBuf, iconSize);
		if (iconRead < 0) {
			file->Close();
			return iconRead;
		}
		if (static_cast<uint32_t>(iconRead) != iconSize) {
			file->Close();
			return -4;
		}
	}

	file->Close();
	return statRet;
}

#ifndef GAMEDATA_NO_ADDCONT_QUERY
bool gamedataCheckAddcontInstalled(const char *addcontDir, int32_t *outOnMemoryCard)
{
	if (addcontDir == NULL)
		return false;

	paf::vector<paf::string> titleIds;
	AppInfoSClientG client;
	bool found = false;
	if (client.Initialize() == 0) {
		for (int32_t i = 0; i < 8; ++i) {
			LsdbQueryCondition cond;
			cond.key = s_addcontDirKeys[i];
			cond.op = LSDB_QUERY_OP_EQUAL;
			cond.mask = 0;
			cond.next = NULL;
			LsdbValue v;
			v.type = 1;
			v.text = new paf::string(addcontDir);
			cond.values.push_back(v);
			client.FindTitles(&cond, &titleIds, false);
			if (!titleIds.empty()) {
				if (outOnMemoryCard != NULL)
					*outOnMemoryCard = 1;
				paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > appInfo(
					new paf::map<uint32_t, LsdbValue>());
				if (client.GetAppInfo(&titleIds[0], &appInfo) == 0) {
					uint32_t orgPathKey = 0x9A9B3542u;
					LsdbValue &orgVal = (*appInfo)[orgPathKey];
					const char *orgPath = (orgVal.type == 1 && orgVal.text != NULL)
						? orgVal.text->c_str() : "";
					if (orgPath != NULL &&
					    sce_paf_strncmp(orgPath, "gro0:",
							    sce_paf_strlen("gro0:")) == 0) {
						uint32_t attrKey = 0x19FAFFCFu;
						LsdbValue &attrVal = (*appInfo)[attrKey];
						int64_t attr = (attrVal.type == 0)
							? attrVal.integer : 0;
						if ((attr & 1) == 0 && outOnMemoryCard != NULL)
							*outOnMemoryCard = 0;
					}
				}
				found = true;
				break;
			}
		}
	}
	return found;
}
#endif

int32_t gamedataReadLocalSfo(const char *dirPath, int32_t parseType, LocalSfoInfo *outInfo)
{
	if (dirPath == NULL || outInfo == NULL)
		return -3;
	if (static_cast<uint32_t>(parseType) >= 4u)
		return -3;

	int32_t corrupted = 0;
	paf::LocalFileStat st;
	if (paf::LocalFile::Getstat(dirPath, &st) == 0) {
		outInfo->ctime = st.st_ctime;
		outInfo->mtime = st.st_mtime;
	}

	if (sce_paf_strrchr(dirPath, '/')[1] == '_') {
		corrupted = 1;
	} else {
		void *buf = sce_paf_memalign(0x40, 0x4000);
		if (buf == NULL) {
			corrupted = 1;
		} else {
			char *slash = sce_paf_strrchr(dirPath, '/');
			if (slash == NULL || validateDirName(slash + 1) < 0) {
				corrupted = 1;
			} else {
				const char *dirName = slash + 1;
				if (parseType == 1) {
					int32_t sfoSize = 0;
					uint32_t iconSize = 0;
					if (readPbpFile(dirPath, buf, 0x4000, &sfoSize,
							NULL, 0, &iconSize) < 0 ||
					    parseSfoBuffer(dirName, 1, buf,
							   static_cast<uint32_t>(sfoSize),
							   &outInfo->param) != 0) {
						corrupted = 1;
					}
				} else {
					char sfoPath[1024];
					if (parseType == 2) {
						sce_paf_snprintf(sfoPath, sizeof(sfoPath) - 1,
								 "%s/sce_sys/param.sfo", dirPath);
					} else {
						sce_paf_snprintf(sfoPath, sizeof(sfoPath) - 1,
								 "%s/PARAM.SFO", dirPath);
					}
					if (paf::LocalFile::Getstat(sfoPath, &st) < 0) {
						corrupted = 1;
					} else if ((parseType == 0 && st.st_size != 4912) ||
						   (parseType == 2 && st.st_size > 0x4000)) {
						corrupted = 1;
					} else if (readAndParseSfoFile(dirName, sfoPath, parseType,
								       buf, 0x4000,
								       &outInfo->param) != 0) {
						corrupted = 1;
					}
				}
			}
			sce_paf_free(buf);
		}
	}

	outInfo->isCorrupted = (corrupted != 0) ? 1 : 0;
	return 0;
}

int32_t gamedataParseLocalSfoBuffer(const char *dirName, int32_t parseType, const void *buf,
				    uint32_t size, LocalSfoInfo *outInfo)
{
	if (dirName == NULL || outInfo == NULL)
		return -3;
	if (static_cast<uint32_t>(parseType) >= 4u)
		return -3;

	outInfo->isCorrupted = (parseSfoBuffer(dirName, parseType, buf, size,
					       &outInfo->param) != 0) ? 1 : 0;
	return 0;
}

int32_t gamedataReadLocalIcon(const char *dirPath, uint32_t maxSize, void *outBuf,
			      uint32_t *outReadSize)
{
	if (dirPath == NULL)
		return -3;

	int32_t sfoSize = 0;
	void *buf = sce_paf_memalign(0x40, 0x4000);
	if (buf == NULL)
		return -1;

	int32_t ret = -4;
	char *slash = sce_paf_strrchr(dirPath, '/');
	if (slash != NULL && validateDirName(slash + 1) >= 0) {
		ret = readPbpFile(dirPath, buf, 0x4000, &sfoSize, outBuf, maxSize, outReadSize);
	}
	sce_paf_free(buf);
	return ret;
}

int32_t gamedataReadPbpData(const char *dirPath, void *sfoBuf, uint32_t sfoBufSize,
			    int32_t *outSfoSize, void *iconBuf, uint32_t iconBufSize,
			    uint32_t *outIconSize)
{
	return readPbpFile(dirPath, sfoBuf, sfoBufSize, outSfoSize, iconBuf, iconBufSize,
			   outIconSize);
}

int32_t gamedataCalcSaveDataDirSize(const char *dirPath, uint64_t *outSize,
				    int32_t (*cancelCb)(void *), void *cancelArg)
{
	uint64_t unused = 0;
	uint32_t fileCount = 0;
	return calcSaveDataDirSizeImpl(dirPath, outSize, &unused, &fileCount, cancelCb, cancelArg);
}

int32_t gamedataSanitizeUtf8String(const paf::string &in, paf::string *out)
{
	return sanitizeUtf8StringImpl(in, out);
}

int32_t gamedataWriteSfoFile(const char *path, const SfoParamWriteSpec *specs)
{
	return writeSfoFileImpl(path, specs);
}

int32_t gamedataValidatePspFileName(const char *name)
{
	return validatePspFileNameImpl(name);
}
