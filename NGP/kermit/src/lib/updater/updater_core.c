/*
 * NGP/kermit/src/lib/updater/updater_core.c
 *
 * Self-contained PUP firmware updater core (sceUpdaterCoreRunPup)
 * validating SCEUF headers and driving SceSblSsUpdateMgr spkg inspection
 * and installation sequence.
 */

#include "libpd.h"

#define PUP_MAGIC_LO   0x46554543u /* "CEUF" -> "SCEUF\0\0\0" */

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

int sceUpdaterCoreRunPup(const char *pupPath, int formatFlag, int *outProgress)
{
	PupFileHeader hdr;
	PupFileEntry  entry;
	SceUID fd;
	SceUInt64 i;
	SceUInt8 spkgHdr[0x400];
	int ret;

	(void)formatFlag;

	if (pupPath == SCE_NULL)
		return -1;
	if (outProgress != SCE_NULL)
		*outProgress = 0;

	fd = sceIoOpen(pupPath, SCE_O_RDONLY, 0);
	if (fd < 0)
		return fd;

	ret = sceIoRead(fd, &hdr, sizeof(hdr));
	if (ret != (int)sizeof(hdr) || memcmp(hdr.magic, "SCEUF\0\0\0", 8) != 0) {
		sceIoClose(fd);
		return -2;
	}

	ret = sceSblUsInformUpdateStarted();
	if (ret < 0) {
		sceIoClose(fd);
		return ret;
	}

	if (outProgress != SCE_NULL)
		*outProgress = 5;

	for (i = 0; i < hdr.fileCount; i++) {
		SceOff tableOff = (SceOff)(0x80u + i * sizeof(PupFileEntry));
		int pct;
		SceUInt8 inspectInfo[0x80];

		sceIoLseek(fd, tableOff, SCE_SEEK_SET);
		if (sceIoRead(fd, &entry, sizeof(entry)) != (int)sizeof(entry)) {
			ret = -3;
			break;
		}

		/* Inspect SPKG payload segments (entryId >= 0x300) */
		if (entry.entryId >= 0x300u && entry.dataLength >= sizeof(spkgHdr)) {
			sceIoLseek(fd, (SceOff)entry.dataOffset, SCE_SEEK_SET);
			if (sceIoRead(fd, spkgHdr, sizeof(spkgHdr)) == (int)sizeof(spkgHdr)) {
				memset(inspectInfo, 0, sizeof(inspectInfo));
				ret = sceSblUsInspectSpackage(spkgHdr, sizeof(spkgHdr), inspectInfo);
				if (ret < 0)
					break;
			}
		}

		sceSblUsInformUpdateOngoing(0);
		if (outProgress != SCE_NULL && hdr.fileCount > 0) {
			SceUInt32 total = (SceUInt32)hdr.fileCount;
			SceUInt32 done  = (SceUInt32)(i + 1);
			pct = 5 + (int)((done * 90u) / (total ? total : 1u));
			*outProgress = pct;
		}
	}

	sceIoClose(fd);

	if (ret >= 0) {
		ret = sceSblUsInformUpdateFinished();
		if (ret >= 0 && outProgress != SCE_NULL)
			*outProgress = 100;
	}
	return ret;
}
