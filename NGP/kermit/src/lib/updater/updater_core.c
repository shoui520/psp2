/*
 * NGP/kermit/src/lib/updater/updater_core.c
 *
 * Self-contained SceUpdaterCore / SceUpdaterSub implementation
 * (sceUpdaterSetUpdateMode, sceUpdaterInitialize, sceUpdaterVerifyPup,
 * sceUpdaterInspectAllSpackage, sceUpdaterUpdateAllSpackage,
 * sceUpdaterFinalize, sceUpdaterGetDetailError) over SceSblSsUpdateMgr,
 * mirroring factTest_3.50_sdk400_base.elf (0x810b9ac8..0x810c1700).
 */

#include "libpd.h"

#define UPDATER_ERR_INVALID_STATE ((int)0x80180002u)
#define UPDATER_ERR_INVALID_ARG   ((int)0x80180006u)
#define UPDATER_ERR_OPEN_FAIL     ((int)0x80180018u)

typedef struct PupFileHeader {
	char      magic[8];
	SceUInt32 pkgVersion;
	SceUInt32 pad0;
	SceUInt64 imageVersion;
	SceUInt64 fileCount;
	SceUInt64 headerLen;
	SceUInt64 packageLen;
} PupFileHeader;

typedef struct PupFileEntry {
	SceUInt64 entryId;
	SceUInt64 dataOffset;
	SceUInt64 dataLength;
	SceUInt64 flags;
} PupFileEntry;

typedef struct SblUsSpackageOpt {
	SceUInt32 size;
	SceUInt32 spkgType;
	SceUInt32 dataAddr;
	SceUInt32 dataSize;
	SceUInt32 extra;
	SceUInt32 reserved[6];
} SblUsSpackageOpt;

typedef struct SblUsStatusOpt {
	SceUInt32 size;
	SceUInt32 reserved[6];
	SceUInt32 out0;
	SceUInt32 out1;
	SceUInt32 out2;
	SceUInt32 out3;
} SblUsStatusOpt;

static int   s_updaterState  = 0;
static void *s_updaterBuf    = SCE_NULL;

static int map_verify_pup_error(int err)
{
	switch ((SceUInt32)err) {
	case 0x800F0002u: return (int)0x80180107u;
	case 0x800F0005u: return (int)0x80180102u;
	case 0x800F000Cu: return (int)0x80180104u;
	case 0x800F0016u: return (int)0x80180101u;
	case 0x800F0023u: return (int)0x80180103u;
	case 0x800F0024u: return (int)0x80180106u;
	case 0x800F0027u: return (int)0x80180105u;
	default:          return err;
	}
}

int sceUpdaterSetUpdateMode(SceUInt32 mode)
{
	SceUInt32 masked = (mode & 0xFFFFFFDFu) - 16u;
	int valid = (masked <= 3u) || ((mode - 32u) <= 3u) || ((mode - 64u) <= 3u);

	if (!valid && mode != 0xFFu)
		return UPDATER_ERR_INVALID_ARG;

	if (mode != 0xFFu) {
		sceIoSync("ud0:", 0);
		sceIoSync("ud0:/PSP2UPDATE/PSP2UPDAT.PUP", 0);
	}
	return sceSblUsSetUpdateMode(mode);
}

int sceUpdaterInitialize(void *initOpt)
{
	SceUInt32 appVer = 0;
	int allowNonQa = 0;
	int ret;

	(void)initOpt;

	if (s_updaterState != 0 && s_updaterState != 2)
		return UPDATER_ERR_INVALID_STATE;

	(void)vshSblAimgrIsCEX();
	(void)sceSblQafMgrIsAllowNonQAPup(&allowNonQa);
	(void)sceSblUsGetApplicableVersion(&appVer);

	if (s_updaterBuf == SCE_NULL) {
		ret = sceSblUsAllocateBuffer(0x100000u, &s_updaterBuf);
		if (ret < 0)
			s_updaterBuf = SCE_NULL;
	}

	s_updaterState = 1;
	return 0;
}

int sceUpdaterVerifyPup(const char *pupPath, int flags)
{
	int ret;

	(void)flags;
	if (pupPath == SCE_NULL)
		return UPDATER_ERR_INVALID_ARG;

	ret = sceSblUsVerifyPup(pupPath);
	if (ret != 0)
		return map_verify_pup_error(ret);
	return 0;
}

int sceUpdaterInspectAllSpackage(const char *pupPath, int flags)
{
	PupFileHeader hdr;
	PupFileEntry entry;
	SceUID fd;
	SceUInt64 i;
	SceUInt8 spkgHdr[0x400];
	SblUsSpackageOpt opt;
	int ret = 0;

	if (s_updaterState == 0 || s_updaterState == 2 || s_updaterState == 5)
		return UPDATER_ERR_INVALID_STATE;
	if (pupPath == SCE_NULL)
		return UPDATER_ERR_INVALID_ARG;

	s_updaterState = 5;
	fd = sceIoOpen(pupPath, SCE_O_RDONLY, 0);
	if (fd < 0) {
		s_updaterState = 6;
		return UPDATER_ERR_OPEN_FAIL;
	}

	if (sceIoRead(fd, &hdr, sizeof(hdr)) != (int)sizeof(hdr) ||
	    memcmp(hdr.magic, "SCEUF\0\0\0", 8) != 0) {
		sceIoClose(fd);
		s_updaterState = 6;
		return UPDATER_ERR_INVALID_ARG;
	}

	(void)sceSblUsVerifyPupHeader(&hdr, sizeof(hdr));

	for (i = 0; i < hdr.fileCount; i++) {
		SceOff tableOff = (SceOff)(0x80u + i * sizeof(PupFileEntry));
		sceIoLseek(fd, tableOff, SCE_SEEK_SET);
		if (sceIoRead(fd, &entry, sizeof(entry)) != (int)sizeof(entry)) {
			ret = UPDATER_ERR_OPEN_FAIL;
			break;
		}

		if (entry.entryId >= 0x300u && entry.dataLength >= sizeof(spkgHdr)) {
			sceIoLseek(fd, (SceOff)entry.dataOffset, SCE_SEEK_SET);
			if (sceIoRead(fd, spkgHdr, sizeof(spkgHdr)) == (int)sizeof(spkgHdr)) {
				memset(&opt, 0, sizeof(opt));
				opt.size = sizeof(opt);
				opt.spkgType = (SceUInt32)entry.entryId;
				opt.dataAddr = (SceUInt32)(uintptr_t)spkgHdr;
				opt.dataSize = sizeof(spkgHdr);
				ret = sceSblUsInspectSpackage((int)entry.entryId, &opt, flags);
				if (ret < 0)
					break;
			}
		}
	}

	sceIoClose(fd);
	s_updaterState = 6;
	return ret;
}

int sceUpdaterUpdateAllSpackage(const char *pupPath, int flags)
{
	PupFileHeader hdr;
	PupFileEntry entry;
	SceUID fd;
	SceUInt64 i;
	SceUInt8 spkgHdr[0x400];
	SblUsSpackageOpt opt;
	int ret;

	if (pupPath == SCE_NULL)
		return UPDATER_ERR_INVALID_ARG;

	fd = sceIoOpen(pupPath, SCE_O_RDONLY, 0);
	if (fd < 0)
		return UPDATER_ERR_OPEN_FAIL;

	if (sceIoRead(fd, &hdr, sizeof(hdr)) != (int)sizeof(hdr) ||
	    memcmp(hdr.magic, "SCEUF\0\0\0", 8) != 0) {
		sceIoClose(fd);
		return UPDATER_ERR_INVALID_ARG;
	}

	ret = sceSblUsInformUpdateStarted();
	if (ret < 0) {
		sceIoClose(fd);
		return ret;
	}

	for (i = 0; i < hdr.fileCount; i++) {
		SceOff tableOff = (SceOff)(0x80u + i * sizeof(PupFileEntry));
		sceIoLseek(fd, tableOff, SCE_SEEK_SET);
		if (sceIoRead(fd, &entry, sizeof(entry)) != (int)sizeof(entry)) {
			ret = UPDATER_ERR_OPEN_FAIL;
			break;
		}

		if (entry.entryId >= 0x300u && entry.dataLength >= sizeof(spkgHdr)) {
			sceIoLseek(fd, (SceOff)entry.dataOffset, SCE_SEEK_SET);
			if (sceIoRead(fd, spkgHdr, sizeof(spkgHdr)) == (int)sizeof(spkgHdr)) {
				memset(&opt, 0, sizeof(opt));
				opt.size = sizeof(opt);
				opt.spkgType = (SceUInt32)entry.entryId;
				opt.dataAddr = (SceUInt32)(uintptr_t)spkgHdr;
				opt.dataSize = sizeof(spkgHdr);
				ret = sceSblUsUpdateSpackage((int)entry.entryId, &opt, flags);
				if (ret < 0)
					break;
			}
		}
		sceSblUsInformUpdateOngoing((int)i);
	}

	sceIoClose(fd);

	if (ret >= 0) {
		(void)sceSblUsCheckSystemIntegrity();
		ret = sceSblUsInformUpdateFinished();
	}
	return ret;
}

int sceUpdaterFinalize(int mode)
{
	int ret = 0;

	if (s_updaterState == 0 || s_updaterState == 2)
		return UPDATER_ERR_INVALID_STATE;

	if (s_updaterBuf != SCE_NULL) {
		sceSblUsReleaseBuffer(s_updaterBuf);
		s_updaterBuf = SCE_NULL;
	}

	s_updaterState = 2;
	if (mode != 0)
		ret = sceSblUsPowerControl(mode);
	return ret;
}

int sceUpdaterGetDetailError(int arg0, int arg1, void *out0, int *outDetail,
                             void *out2, SceUInt32 *out3)
{
	SblUsStatusOpt opt;

	memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	opt.out0 = (SceUInt32)(uintptr_t)out0;
	opt.out1 = (SceUInt32)(uintptr_t)outDetail;
	opt.out2 = (SceUInt32)(uintptr_t)out2;
	opt.out3 = (SceUInt32)(uintptr_t)out3;
	return sceSblUsGetStatus(arg0, arg1, &opt);
}

int sceUpdaterVerifyPupSegment(const void *seg, SceSize size, int index)
{
	return sceSblUsVerifyPupSegment(seg, size, index);
}

int sceUpdaterVerifyPupSegmentById(int id, const void *seg, SceSize size)
{
	return sceSblUsVerifyPupSegmentById(id, seg, size);
}

int sceUpdaterVerifyPupWatermark(const void *wm, SceSize size)
{
	return sceSblUsVerifyPupWatermark(wm, size);
}

int sceUpdaterVerifyPupAdditionalSign(const void *sig, SceSize size)
{
	return sceSblUsVerifyPupAdditionalSign(sig, size);
}

int sceUpdaterExtractSpackage(int spkgType, void *dst, SceSize size, int flags)
{
	SblUsSpackageOpt opt;

	memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	opt.spkgType = (SceUInt32)spkgType;
	opt.dataAddr = (SceUInt32)(uintptr_t)dst;
	opt.dataSize = size;
	return sceSblUsExtractSpackage(spkgType, &opt, flags);
}

int sceUpdaterGetExtractSpackage(int spkgType, int subId, void *dst, SceSize size)
{
	SblUsSpackageOpt opt;

	memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	opt.spkgType = (SceUInt32)spkgType;
	opt.dataAddr = (SceUInt32)(uintptr_t)dst;
	opt.dataSize = size;
	return sceSblUsGetExtractSpackage(spkgType, subId, &opt);
}

int sceUpdaterSetSwInfoInt(const char *key, int val)
{
	return sceSblUsSetSwInfoInt(key, val);
}

int sceUpdaterSetSwInfoStr(const char *key, const char *val)
{
	return sceSblUsSetSwInfoStr(key, val);
}

int sceUpdaterSetSwInfoBin(const char *key, const void *val, SceSize size)
{
	return sceSblUsSetSwInfoBin(key, val, size);
}
