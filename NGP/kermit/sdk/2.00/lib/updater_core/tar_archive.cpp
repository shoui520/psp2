/*
 * NGP/kermit/sdk/2.00/lib/updater_core/tar_archive.cpp
 *
 * Self-contained USTAR / GNU-longname TAR archive index parser
 * (0x8100ce08..0x8100d36e in manu_updater_peri1.elf).
 */

#include "updater_core_internal.h"

struct TarHeaderBlock {
	char name[100];        /* +0x000 */
	char mode[8];          /* +0x064 */
	char uid[8];           /* +0x06C */
	char gid[8];           /* +0x074 */
	char size[12];         /* +0x07C */
	char mtime[12];        /* +0x088 */
	char chksum[8];        /* +0x094 */
	char typeflag;         /* +0x09C */
	char linkname[100];    /* +0x09D */
	char magic[6];         /* +0x101 */
	char version[2];       /* +0x107 */
	char uname[32];        /* +0x109 */
	char gname[32];        /* +0x129 */
	char devmajor[8];      /* +0x149 */
	char devminor[8];      /* +0x151 */
	char prefix[155];      /* +0x159 */
	char padding[12];      /* +0x1F4..0x200 */
};

/* 0x8100ce58 */
TarArchive::TarArchive()
	: m_dirs(4u), m_files(4u), m_remainingFiles(0)
{
}

/* 0x8100ce08 / 0x8100ce2c */
TarArchive::~TarArchive()
{
}

/* 0x8100ce80 */
int TarArchive::resetCounts()
{
	m_dirs.resetCount();
	m_files.resetCount();
	return 0;
}

/* 0x8100ce8c */
int TarArchive::clear()
{
	SceUInt32 i;

	for (i = 0; i < m_dirs.count(); i++)
		g_updaterFree(m_dirs.get(i));
	for (i = 0; i < m_files.count(); i++)
		g_updaterFree(m_files.get(i));

	m_dirs.resetCount();
	m_files.resetCount();
	return 0;
}

/* 0x8100d020 */
int TarArchive::parse(const void *tarData, SceUInt32 tarSize)
{
	const SceUInt8 *base = (const SceUInt8 *)tarData;
	char fullPath[512];
	SceUInt64 offset = 0uLL;
	SceUInt32 blockIdx = 0u;
	int longNameState = 255;

	for (;;) {
		const TarHeaderBlock *hdr = (const TarHeaderBlock *)(base + offset);

		if (hdr->name[0] == '\0')
			break;

		blockIdx++;
		offset += 512uLL;

		if ((char)longNameState == 'L') {
			if (hdr->prefix[0] == '/')
				sceClibStrncpy(fullPath, hdr->name, sizeof(fullPath));
			else
				sceClibSnprintf(fullPath, sizeof(fullPath), "/%s", hdr->name);
			longNameState = 0;
			continue;
		}

		if (hdr->typeflag == '0' || hdr->typeflag == '\0' || hdr->typeflag == '5') {
			SceUInt32 mode;

			if (longNameState != 0) {
				if (hdr->prefix[0] == '/')
					sceClibSnprintf(fullPath, sizeof(fullPath), "%s%s", hdr->prefix, hdr->name);
				else
					sceClibSnprintf(fullPath, sizeof(fullPath), "/%s%s", hdr->prefix, hdr->name);
			} else {
				longNameState = 255;
			}

			mode = (SceUInt32)(sceClibStrtoll(hdr->mode, SCE_NULL, 8) & 0x1FFLL);
			if (hdr->typeflag == '5') {
				TarDirRecord *dirRec = (TarDirRecord *)g_updaterMemalign(512u, sizeof(TarDirRecord));
				sceClibStrncpy(dirRec->path, fullPath, sizeof(dirRec->path));
				dirRec->mode = mode;
				m_dirs.append(dirRec);
			} else {
				TarFileRecord *fileRec = (TarFileRecord *)g_updaterMemalign(512u, sizeof(TarFileRecord));
				SceUInt32 fsize;
				SceUInt32 fblocks;

				sceClibStrncpy(fileRec->path, fullPath, sizeof(fileRec->path));
				fsize = (SceUInt32)sceClibStrtoll(hdr->size, SCE_NULL, 8);
				fileRec->size = fsize;
				fileRec->mode = mode;
				fileRec->dataOffset = blockIdx << 9;
				m_files.append(fileRec);

				fblocks = (fsize + 511u) >> 9;
				blockIdx += fblocks;
				offset += (SceUInt64)(fblocks << 9);
			}
		} else if (hdr->typeflag == 'L') {
			longNameState = 'L';
		}

		if (offset > (SceUInt64)tarSize)
			break;
	}

	m_remainingFiles = (int)m_files.count();
	return 0;
}

/* 0x8100d1f8 */
int TarArchive::getFileCount(SceUInt32 *outCount)
{
	*outCount = m_files.count();
	return 0;
}

/* 0x8100d200 */
int TarArchive::findFile(const char *path, SceUInt32 *outSize, SceUInt32 *outOffset)
{
	SceUInt32 count = m_files.count();
	SceSize len = sceClibStrnlen(path, 0x100u);
	SceUInt32 i;

	for (i = 0; i < count; i++) {
		TarFileRecord *rec = (TarFileRecord *)m_files.get(i);
		if (sceClibStrncmp(path, rec->path, len) == 0) {
			*outSize = rec->size;
			*outOffset = rec->dataOffset;
			m_remainingFiles--;
			return 0;
		}
	}
	return SCE_UPDATER_ERR_TAR_NOT_FOUND;
}
