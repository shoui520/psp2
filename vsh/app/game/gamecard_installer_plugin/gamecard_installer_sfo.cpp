/*
 * SceGameCardInstallerPlugin: a param.sfo of the card read whole and looked up
 * (0x810077F4..0x81007E9E).
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_stat.h>
#include <std/new>
#include <std/string.h>
#include "gamecard_installer_sfo.h"

extern "C" int vshSblAuthMgrVerifySpsfo(const char *path, void *sfo, SceSize size);

#define SCE_HEADER_MAGIC	0x53434500	/* "SCE\0", as its bytes read */
#define SCE_HEADER_TYPE_SPSFO	6
#define SPSFO_MAX_SIZE		0x2000000

/* a big-endian word of a signed file's header */
static inline SceUInt32 gameCardSfoSwap32(SceUInt32 value)
{
	SceUInt32 swapped = value >> 24 & 0xff;

	swapped |= (value >> 16 & 0xff) << 8;
	swapped |= (value >> 8 & 0xff) << 16;
	swapped |= (value & 0xff) << 24;
	return swapped;
}

/* the header of a signed file */
struct SceFileHeader {
	SceUInt32 magic;
	SceUInt32 version;
	SceUInt16 platform;
	SceUInt16 type;
	SceUInt32 metaOffset;
	SceUInt64 headerSize;
};

/* what follows it in a signed param.sfo */
struct SpsfoInfo {
	SceUInt32 reserved;
	SceUInt32 paddingSize;
	SceUInt32 dataSize;
};

/* a signed param.sfo verified in place: its size becomes its data's (0x810077F4) */
int gameCardSfoVerify(const char *path, SceFileHeader *header, SceUInt32 *size)
{
	if (gameCardSfoSwap32(header->magic) != SCE_HEADER_MAGIC)
		return GAMECARD_INSTALLER_ERROR_SFO;
	if (header->type != SCE_HEADER_TYPE_SPSFO)
		return GAMECARD_INSTALLER_ERROR_SFO;

	SceUInt64 headerSize = header->headerSize;
	SpsfoInfo *info = (SpsfoInfo *)((char *)header + (SceUInt32)headerSize);

	if ((char *)header + *size < (char *)info)
		return GAMECARD_INSTALLER_ERROR_SFO;

	SceUInt32 dataSize = (SceUInt32)(*size - (headerSize + info->paddingSize));

	if (dataSize > SPSFO_MAX_SIZE || info->dataSize != dataSize)
		return GAMECARD_INSTALLER_ERROR_SFO;

	int ret = vshSblAuthMgrVerifySpsfo(path, header, dataSize);

	if (ret < 0)
		return ret;

	*size = dataSize;
	return 0;
}

int gameCardSfoOpen(const char *path, GameCardSfoFile *sfo, bool verify)
{
	SceIoStat stat;

	sce_paf_memset(&stat, 0, sizeof(stat));

	int ret = sceIoGetstat(path, &stat);

	if (ret < 0)
		return ret;

	SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);

	if (fd < 0)
		return fd;

	sfo->buffer = new char[stat.st_size];
	if (sfo->buffer != NULL) {
		bool failed = true;

		sfo->data = sfo->buffer;
		ret = sceIoRead(fd, sfo->buffer, stat.st_size);
		if (ret >= 0) {
			sfo->size = stat.st_size;
			if (verify)
				gameCardSfoVerify(path, (SceFileHeader *)sfo->data,
						  (SceUInt32 *)&sfo->size);
			ret = sfoOpen(sfo->data, sfo->size, &sfo->handle);
			if (ret >= 0)
				failed = false;
		}
		if (failed) {
			delete[] sfo->buffer;
			sfo->data = NULL;
		}
	}
	sceIoClose(fd);

	return ret;
}

int gameCardSfoGetParam(GameCardSfoFile *sfo, const char *key, const void **value, SceSize *len,
			SceSize *maxLen)
{
	void *param;
	const char *name;
	int ret = sfoFindParam(sfo->handle, key, &param);

	if (ret < 0)
		return ret;

	ret = sfoGetParamInfo(sfo->handle, param, &name, len, maxLen);
	if (ret < 0)
		return ret;

	if (*maxLen < *len)
		return GAMECARD_INSTALLER_ERROR_SFO;

	if (value != NULL) {
		ret = sfoGetParamValue(sfo->handle, param, value);
		if (ret < 0)
			return ret;
	}
	return 0;
}

int gameCardSfoGetParamSized(GameCardSfoFile *sfo, const char *key, const void **value,
			     SceSize *len, SceSize *maxLen, SceSize size)
{
	void *param;
	const char *name;
	int ret = sfoFindParam(sfo->handle, key, &param);

	if (ret < 0)
		return ret;

	ret = sfoGetParamInfo(sfo->handle, param, &name, len, maxLen);
	if (ret < 0)
		return ret;

	if (*maxLen < *len)
		return GAMECARD_INSTALLER_ERROR_SFO;
	if (size < *len)
		return GAMECARD_INSTALLER_ERROR_SFO;

	if (value != NULL) {
		ret = sfoGetParamValue(sfo->handle, param, value);
		if (ret < 0)
			return ret;
	}
	return 0;
}

int gameCardSfoClose(GameCardSfoFile *sfo)
{
	int ret = sfoClose(sfo->handle);

	delete[] sfo->buffer;
	sfo->data = NULL;
	return ret;
}

/* the key of the system language's text, the default's for any other (0x81007A94) */
const char *gameCardSfoTitleKey(SceInt32 language)
{
	switch (language) {
	case 0:
		return "TITLE_00";
	case 1:
		return "TITLE_01";
	case 2:
		return "TITLE_02";
	case 3:
		return "TITLE_03";
	case 4:
		return "TITLE_04";
	case 5:
		return "TITLE_05";
	case 6:
		return "TITLE_06";
	case 7:
		return "TITLE_07";
	case 8:
		return "TITLE_08";
	case 9:
		return "TITLE_09";
	case 10:
		return "TITLE_10";
	case 11:
		return "TITLE_11";
	case 12:
		return "TITLE_12";
	case 13:
		return "TITLE_13";
	case 14:
		return "TITLE_14";
	case 15:
		return "TITLE_15";
	case 16:
		return "TITLE_16";
	case 17:
		return "TITLE_17";
	case 18:
		return "TITLE_18";
	case 19:
		return "TITLE_19";
	default:
		return "TITLE";
	}
}

/* the key of the system language's text, the default's for any other (0x81007B98) */
const char *gameCardSfoAcTitleKey(SceInt32 language)
{
	switch (language) {
	case 0:
		return "ACINST_TITLE_00";
	case 1:
		return "ACINST_TITLE_01";
	case 2:
		return "ACINST_TITLE_02";
	case 3:
		return "ACINST_TITLE_03";
	case 4:
		return "ACINST_TITLE_04";
	case 5:
		return "ACINST_TITLE_05";
	case 6:
		return "ACINST_TITLE_06";
	case 7:
		return "ACINST_TITLE_07";
	case 8:
		return "ACINST_TITLE_08";
	case 9:
		return "ACINST_TITLE_09";
	case 10:
		return "ACINST_TITLE_10";
	case 11:
		return "ACINST_TITLE_11";
	case 12:
		return "ACINST_TITLE_12";
	case 13:
		return "ACINST_TITLE_13";
	case 14:
		return "ACINST_TITLE_14";
	case 15:
		return "ACINST_TITLE_15";
	case 16:
		return "ACINST_TITLE_16";
	case 17:
		return "ACINST_TITLE_17";
	case 18:
		return "ACINST_TITLE_18";
	case 19:
		return "ACINST_TITLE_19";
	default:
		return "ACINST_TITLE";
	}
}

/* the key of the system language's text, the default's for any other (0x81007C9A) */
const char *gameCardSfoAcGuideNoAppKey(SceInt32 language)
{
	switch (language) {
	case 0:
		return "ACINST_GUIDE_NOAPP_00";
	case 1:
		return "ACINST_GUIDE_NOAPP_01";
	case 2:
		return "ACINST_GUIDE_NOAPP_02";
	case 3:
		return "ACINST_GUIDE_NOAPP_03";
	case 4:
		return "ACINST_GUIDE_NOAPP_04";
	case 5:
		return "ACINST_GUIDE_NOAPP_05";
	case 6:
		return "ACINST_GUIDE_NOAPP_06";
	case 7:
		return "ACINST_GUIDE_NOAPP_07";
	case 8:
		return "ACINST_GUIDE_NOAPP_08";
	case 9:
		return "ACINST_GUIDE_NOAPP_09";
	case 10:
		return "ACINST_GUIDE_NOAPP_10";
	case 11:
		return "ACINST_GUIDE_NOAPP_11";
	case 12:
		return "ACINST_GUIDE_NOAPP_12";
	case 13:
		return "ACINST_GUIDE_NOAPP_13";
	case 14:
		return "ACINST_GUIDE_NOAPP_14";
	case 15:
		return "ACINST_GUIDE_NOAPP_15";
	case 16:
		return "ACINST_GUIDE_NOAPP_16";
	case 17:
		return "ACINST_GUIDE_NOAPP_17";
	case 18:
		return "ACINST_GUIDE_NOAPP_18";
	case 19:
		return "ACINST_GUIDE_NOAPP_19";
	default:
		return "ACINST_GUIDE_NOAPP";
	}
}

/* the key of the system language's text, the default's for any other (0x81007D9C) */
const char *gameCardSfoAcGuideFinishKey(SceInt32 language)
{
	switch (language) {
	case 0:
		return "ACINST_GUIDE_FINISH_00";
	case 1:
		return "ACINST_GUIDE_FINISH_01";
	case 2:
		return "ACINST_GUIDE_FINISH_02";
	case 3:
		return "ACINST_GUIDE_FINISH_03";
	case 4:
		return "ACINST_GUIDE_FINISH_04";
	case 5:
		return "ACINST_GUIDE_FINISH_05";
	case 6:
		return "ACINST_GUIDE_FINISH_06";
	case 7:
		return "ACINST_GUIDE_FINISH_07";
	case 8:
		return "ACINST_GUIDE_FINISH_08";
	case 9:
		return "ACINST_GUIDE_FINISH_09";
	case 10:
		return "ACINST_GUIDE_FINISH_10";
	case 11:
		return "ACINST_GUIDE_FINISH_11";
	case 12:
		return "ACINST_GUIDE_FINISH_12";
	case 13:
		return "ACINST_GUIDE_FINISH_13";
	case 14:
		return "ACINST_GUIDE_FINISH_14";
	case 15:
		return "ACINST_GUIDE_FINISH_15";
	case 16:
		return "ACINST_GUIDE_FINISH_16";
	case 17:
		return "ACINST_GUIDE_FINISH_17";
	case 18:
		return "ACINST_GUIDE_FINISH_18";
	case 19:
		return "ACINST_GUIDE_FINISH_19";
	default:
		return "ACINST_GUIDE_FINISH";
	}
}
