/*
 * NGP/kermit/sdk/2.00/lib/updater_core/spkg_group_fs.cpp
 *
 * Self-contained SpkgGroupFsImage (os0: / vs0: RAM FAT image builder & flasher)
 * (0x81008818..0x8100a784 in manu_updater_peri1.elf).
 */

#include "updater_core_internal.h"

extern UpdateParallelOperation *updaterGetActiveParallelOp(void);

/* Exact Sony tables from manu_updater_peri1.elf */
/* 0x8101D958: spkgType -> Sony partition ID (21=os0 -> 3, 22=vs0 -> 4) */
static const SceUInt8 s_fsPartIdBySpkgType[26] = {
	0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 3, 4, 0,
	0, 0
};

/* 0x8101D978: spkgType -> VSH mount ID (22=vs0 -> 0x300) */
static const int s_fsMountIdBySpkgType[26] = {
	0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, UPDATER_VSH_MOUNT_VS0, 0,
	0, 0
};

/* 0x8101DA48: spkgType -> mount point string */
static const char *const s_fsMountPathBySpkgType[26] = {
	"", "", "", "", "", "", "", "",
	"", "", "", "", "", "", "", "",
	"", "", "", "", "", "os0:", "vs0:", "",
	"", ""
};

/* 0x8101DAB0: spkgType -> block device path */
static const char *const s_fsBlockDevBySpkgType[26] = {
	"", "", "", "", "", "", "", "",
	"", "", "", "", "", "", "", "",
	"", "", "", "", "", "sdstor0:int-lp-ina-os", "sdstor0:int-lp-ign-vsh", "",
	"", ""
};

/* 0x8101DC48 / 0x8101CED0: spkgType -> RAM FAT memblock size (16 MiB for os0, 200 MiB for vs0) */
static const SceUInt32 s_fsImageSizeBySpkgType[26] = {
	0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0x01000000u, 0x0C800000u, 0,
	0, 0
};

/* 0x8101CC68: spkgType -> logical filesystem volume size (16 MiB for os0, 256 MiB for vs0) */
static const SceUInt32 s_fsVolumeSizeBySpkgType[26] = {
	0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0x01000000u, 0x10000000u, 0,
	0, 0
};

/* 0x8101DB28 / 0x8101CDB0: cluster sizes indexed by partition table slot */
static const SceUInt32 s_partClusterSizeBySlot[16] = {
	0x0000u, 0x0000u, 0x0000u, 0x1000u,
	0x1000u, 0x4000u, 0x1000u, 0x1000u,
	0x1000u, 0x4000u, 0x4000u, 0x8000u,
	0x8000u, 0x0000u, 0x0000u, 0x0000u
};

/* 0x81008ae8 */
SpkgGroupFsImage::SpkgGroupFsImage()
	: m_fileListBuf(SCE_NULL), m_padFs(0), m_memBlockUid(0), m_memBlockBase(SCE_NULL),
	  m_fileListOffset(0), m_serialNumber(0), m_extractBuf(SCE_NULL),
	  m_tarEntryIndex(0), m_reservedFs(0), m_padFs2(0)
{
	sceClibMemset(&m_fileListEntry, 0, sizeof(m_fileListEntry));
	sceClibMemset(m_currentDir, 0, sizeof(m_currentDir));
	m_tarArchive.resetCounts();
}

/* 0x81008a94 / 0x81008abc */
SpkgGroupFsImage::~SpkgGroupFsImage()
{
}

/* 0x81008810 */
void SpkgGroupFsImage::markEntrySkipped(SpkgEntry *entry)
{
	entry->state = SPKG_STATE_SKIPPED;
}

/* 0x81008818 */
void SpkgGroupFsImage::setFileListSpkg(const SpkgEntry *entry)
{
	sceClibMemcpy(&m_fileListEntry, entry, sizeof(m_fileListEntry));
}

/* 0x81008824 */
int SpkgGroupFsImage::estimateTime(SpkgTimeEstimate *outEst)
{
	SpkgEntry *first = (SpkgEntry *)m_entries.get(0);
	SceUInt64 totalBytes = 0;
	SceUInt64 freeBytes = 0;
	int ret;

	ret = sceFsUtilGetDevSize(s_fsMountPathBySpkgType[first->spkgType], &totalBytes, &freeBytes);
	if (ret < 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_SPKG_FS, 406, ret);
	}

	{
		SceUInt64 usedBytes = totalBytes - freeBytes;
		float totalSzF = (float)m_totalFileSize;
		float inspectF = (totalSzF / 12623.78f) + (totalSzF / 16779.12f) +
		                 ((float)m_entries.count() * 20.3f);
		SceUInt64 inspectMs = (SceUInt64)inspectF;
		float listSzF = (float)m_fileListEntry.fileSize;
		double updateD = (double)((listSzF / 16779.12f) + (listSzF / 12623.78f)) +
		                 ((double)inspectMs * 1.5) +
		                 (double)((float)usedBytes / 4374.0f) +
		                 (double)((float)totalBytes / 6005.0f);

		m_estInspectMs = inspectMs;
		m_estUpdateMs = (SceUInt64)updateD;
	}

	outEst->inspectMs = m_estInspectMs;
	outEst->updateMs = m_estUpdateMs;
	return 0;
}

/* 0x810089ac */
int SpkgGroupFsImage::enqueueUpdateTasks(SceUID pupFd)
{
	UpdateParallelOperation *par = updaterGetActiveParallelOp();
	void *item = SCE_NULL;
	UpdateTask *task;
	int ret;

	(void)pupFd;
	ret = par->freeChannel().dequeue(&item, 1);
	if (ret < 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_SPKG_FS, 272, ret);
		return ret;
	}

	task = (UpdateTask *)item;
	ret = task->configure(0u, UPDATER_OP_UPDATE, this, 0);
	if (ret < 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_SPKG_FS, 281, ret);
		return ret;
	}

	ret = par->workChannel().enqueue(task, 1);
	if (ret < 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_SPKG_FS, 295, ret);
		return ret;
	}
	return 0;
}

/* 0x81008b44 */
int SpkgGroupFsImage::allocMemFsBlock()
{
	SpkgEntry *first = (SpkgEntry *)m_entries.get(0);
	void *base = SCE_NULL;
	SceUID uid;
	int ret;

	uid = sceKernelAllocMemBlock("Updater Memory File System",
	                             SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,
	                             s_fsImageSizeBySpkgType[first->spkgType], SCE_NULL);
	m_memBlockUid = uid;
	if (uid < 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_SPKG_FS, 549, uid);
		return SCE_UPDATER_ERR_ALLOC_MEMBLOCK;
	}

	ret = sceKernelGetMemBlockBase(uid, &base);
	if (ret < 0) {
		int freeRet;
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %d : %x\n", UPDATER_LOG_TAG_SPKG_FS, 557, uid, ret);
		freeRet = sceKernelFreeMemBlock(m_memBlockUid);
		if (freeRet < 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_SPKG_FS, 580, freeRet);
		}
		return SCE_UPDATER_ERR_MEMBLOCK_BASE;
	}

	m_memBlockBase = base;
	return 0;
}

/* 0x81008c50 */
int SpkgGroupFsImage::initMemFs()
{
	SpkgEntry *first = (SpkgEntry *)m_entries.get(0);
	SceUInt8 partId = s_fsPartIdBySpkgType[first->spkgType];
	int slot;
	SceUInt32 clusterSize;
	int ret;

	switch (partId) {
	case 1:  slot = 0; break;
	case 2:  slot = 1; break;
	case 3:  slot = 3; break;
	case 12: slot = 5; break;
	case 6:  slot = 6; break;
	case 4:  slot = 7; break;
	case 5:  slot = 8; break;
	case 11: slot = 9; break;
	case 14: slot = 10; break;
	case 7:  slot = 11; break;
	case 8:  slot = 12; break;
	case 0:  slot = 13; break;
	default: return SCE_UPDATER_ERR_INVALID_ARG;
	}

	clusterSize = s_partClusterSizeBySlot[slot];
	ret = allocMemFsBlock();
	if (ret != 0)
		return ret;

	ret = m_memFs.initialize(512u, clusterSize,
	                         (SceInt64)s_fsVolumeSizeBySpkgType[first->spkgType],
	                         SCE_NULL, m_serialNumber, m_memBlockBase);
	if (ret != 0) {
		int freeRet = sceKernelFreeMemBlock(m_memBlockUid);
		if (freeRet < 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_SPKG_FS, 580, freeRet);
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_SPKG_FS, 519,
			           SCE_UPDATER_ERR_FREE_MEMBLOCK);
		}
	}
	return ret;
}

/* 0x81008d8c */
int SpkgGroupFsImage::parseSerialNumber()
{
	const char prefix[] = "### serialNumber: 0x";
	SceSize prefixLen = sceClibStrnlen(prefix, 0x100u);
	const char *buf = m_fileListBuf;
	SceUInt32 maxLen = (SceUInt32)m_fileListEntry.unpackedSize;
	SceUInt32 pos;
	SceUInt32 val = 0u;

	if (sceClibStrncmp(buf, prefix, prefixLen) != 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d)\n", SCE_UPDATER_ERR_SERIAL_PARSE, 649);
		return SCE_UPDATER_ERR_SERIAL_PARSE;
	}

	m_serialNumber = 0u;
	pos = prefixLen;
	while (pos < maxLen && buf[pos] != '\n') {
		char c = buf[pos];
		SceUInt32 digit;

		if (pos > prefixLen + 7u) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d)\n", SCE_UPDATER_ERR_SERIAL_PARSE, 663);
			return SCE_UPDATER_ERR_SERIAL_PARSE;
		}
		if (c >= '0' && c <= '9')
			digit = (SceUInt32)(c - '0');
		else if (c >= 'A' && c <= 'F')
			digit = (SceUInt32)(c - 'A' + 10);
		else if (c >= 'a' && c <= 'f')
			digit = (SceUInt32)(c - 'a' + 10);
		else {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d)\n", SCE_UPDATER_ERR_SERIAL_PARSE, 679);
			return SCE_UPDATER_ERR_SERIAL_PARSE;
		}
		val = (val << 4) | digit;
		m_serialNumber = val;
		pos++;
	}

	if (pos < maxLen && buf[pos] == '\n')
		pos++;
	m_fileListOffset = (int)pos;
	return 0;
}

/* 0x810090ac */
int SpkgGroupFsImage::allocExtractBuffer()
{
	SceUInt32 count = m_entries.count();
	SceUInt32 maxSize = 0u;
	SceUInt32 i;

	for (i = 0; i < count; i++) {
		SpkgEntry *e = (SpkgEntry *)m_entries.get(i);
		if ((SceUInt32)e->unpackedSize > maxSize)
			maxSize = (SceUInt32)e->unpackedSize;
	}

	m_extractBuf = (SceUInt8 *)g_updaterMalloc(maxSize);
	if (m_extractBuf == SCE_NULL) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %d\n", UPDATER_LOG_TAG_SPKG_FS, 716, (int)maxSize);
		return SCE_UPDATER_ERR_NOMEM;
	}
	return 0;
}

/* 0x81009244 */
int SpkgGroupFsImage::mountPartition()
{
	SpkgEntry *first = (SpkgEntry *)m_entries.get(0);
	int mountId = s_fsMountIdBySpkgType[first->spkgType];
	int ret;

	if (mountId == 0)
		return 0;

	ret = sblVshIoMount(mountId, SCE_NULL, 0, 0, 0, 0);
	if (ret < 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : [%d] : %x\n",
		           UPDATER_LOG_TAG_SPKG_FS, 745, (int)first->spkgType, ret);
		return SCE_UPDATER_ERR_MOUNT;
	}
	return 0;
}

/* 0x810092cc */
int SpkgGroupFsImage::unmountPartition()
{
	SpkgEntry *first = (SpkgEntry *)m_entries.get(0);
	int mountId = s_fsMountIdBySpkgType[first->spkgType];

	if (mountId != 0)
		vshIoUmount(mountId, 1, 0, 0);
	return 0;
}

/* 0x8100930c */
int SpkgGroupFsImage::mapExtractStartError(int spkgType, int sblErr)
{
	SceUInt32 base;

	if (spkgType == 21)
		base = 0x801806B0u;
	else if (spkgType == 22)
		base = 0x801806B8u;
	else if (spkgType == 4)
		base = 0x801806C0u;
	else
		return 0;

	switch (sblErr) {
	case SCE_SBL_ERR_NOT_SUPPORTED: return (int)(base + 0x1u);
	case SCE_SBL_ERR_INVAL:         return (int)(base + 0x2u);
	case SCE_SBL_ERR_BUSY:          return (int)(base + 0x3u);
	case SCE_SBL_ERR_NOMEM:         return (int)(base + 0x4u);
	case SCE_SBL_ERR_CORRUPT:       return (int)(base + 0x5u);
	default:                        return sblErr;
	}
}

/* 0x81009478 */
int SpkgGroupFsImage::mapExtractResultError(int spkgType, int sblErr)
{
	SceUInt32 base;

	if (spkgType == 21)
		base = 0x801806D0u;
	else if (spkgType == 22)
		base = 0x801806E0u;
	else if (spkgType == 4)
		base = 0x801806F0u;
	else
		return 0;

	switch (sblErr) {
	case SCE_SBL_ERR_INVAL:         return (int)(base + 0x5u);
	case SCE_SBL_ERR_VERSION:       return (int)(base + 0x6u);
	case SCE_SBL_ERR_SAME_VERSION:  return (int)(base + 0x7u);
	case SCE_SBL_ERR_OLDER_VERSION: return sblErr;
	case SCE_SBL_ERR_BAD_FORMAT:    return (int)(base + 0x9u);
	case SCE_SBL_ERR_VERIFY_FAIL:   return (int)(base + 0xAu);
	case SCE_SBL_ERR_NOMEM:         return (int)(base + 0xBu);
	case SCE_SBL_ERR_NOENT:         return (int)(base + 0xCu);
	case SCE_SBL_ERR_CORRUPT:       return (int)(base + 0xDu);
	default:                        return sblErr;
	}
}

/* 0x810096ec */
int SpkgGroupFsImage::extractSpkg(SceUID pupFd, const SpkgEntry *entry, void *outBuf)
{
	void *sblBuf = SCE_NULL;
	int reqId = 0;
	int detailErr = 0;
	int ret;
	int relRet;

	ret = sblUsAllocateBuffer((SceSize)entry->fileSize, &sblBuf);
	if (ret != 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %u: %x\n",
		           UPDATER_LOG_TAG_SPKG_FS, 1039, (unsigned int)entry->fileSize, ret);
		switch (ret) {
		case SCE_SBL_ERR_INVAL:         ret = (int)0x801804D1u; break;
		case SCE_SBL_ERR_NOMEM:         ret = (int)0x801804D2u; break;
		case SCE_SBL_ERR_NOT_SUPPORTED: ret = (int)0x801804D3u; break;
		default: break;
		}
		goto release_buf;
	}

	ret = readEntryData(pupFd, entry, sblBuf);
	if (ret != 0)
		goto release_buf;

	{
		int flags = getInspectFlags();
		int extRet = sblUsExtractSpackage(3, sblBuf, (SceSize)entry->fileSize, flags, &reqId);
		if (extRet != 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %d %llu %x : %x\n",
			           UPDATER_LOG_TAG_SPKG_FS, 1079, 3, entry->fileSize, flags, extRet);
			ret = mapExtractStartError((int)entry->spkgType, extRet);
			goto release_buf;
		}
	}

	ret = pollStatus(3, reqId, &detailErr);
	if (ret != 0) {
		if (entry->spkgType == 21u) {
			switch (ret) {
			case SCE_SBL_ERR_INVAL: ret = (int)0x801806D1u; break;
			case SCE_SBL_ERR_NOENT: ret = (int)0x801806D2u; break;
			case SCE_SBL_ERR_NOMEM: ret = (int)0x801806D3u; break;
			default: break;
			}
		} else if (entry->spkgType == 22u) {
			switch (ret) {
			case SCE_SBL_ERR_INVAL: ret = (int)0x801806E1u; break;
			case SCE_SBL_ERR_NOENT: ret = (int)0x801806E2u; break;
			case SCE_SBL_ERR_NOMEM: ret = (int)0x801806E3u; break;
			default: break;
			}
		} else if (entry->spkgType == 4u) {
			switch (ret) {
			case SCE_SBL_ERR_INVAL: ret = (int)0x801806F1u; break;
			case SCE_SBL_ERR_NOENT: ret = (int)0x801806F2u; break;
			case SCE_SBL_ERR_NOMEM: ret = (int)0x801806F3u; break;
			default: break;
			}
		} else {
			ret = 0;
		}
		goto release_buf;
	}

	if (detailErr != 0) {
		ret = mapExtractResultError((int)entry->spkgType, detailErr);
		goto release_buf;
	}

	{
		int getRet = sblUsGetExtractSpackage(3, reqId, (int)entry->packedSize,
		                                     (SceSize)entry->unpackedSize, outBuf);
		if (getRet != 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %d %u %llu %llu : %x\n",
			           UPDATER_LOG_TAG_SPKG_FS, 1108, 3, (unsigned int)reqId,
			           entry->packedSize, entry->unpackedSize, getRet);
			if (entry->spkgType == 21u) {
				switch (getRet) {
				case SCE_SBL_ERR_INVAL: ret = (int)0x80180701u; break;
				case SCE_SBL_ERR_NOENT: ret = (int)0x80180702u; break;
				case SCE_SBL_ERR_NOMEM: ret = (int)0x80180703u; break;
				default: ret = getRet; break;
				}
			} else if (entry->spkgType == 22u) {
				switch (getRet) {
				case SCE_SBL_ERR_INVAL: ret = (int)0x80180709u; break;
				case SCE_SBL_ERR_NOENT: ret = (int)0x8018070Au; break;
				case SCE_SBL_ERR_NOMEM: ret = (int)0x8018070Bu; break;
				default: ret = getRet; break;
				}
			} else if (entry->spkgType == 4u) {
				switch (getRet) {
				case SCE_SBL_ERR_INVAL: ret = (int)0x80180711u; break;
				case SCE_SBL_ERR_NOENT: ret = (int)0x80180712u; break;
				case SCE_SBL_ERR_NOMEM: ret = (int)0x80180713u; break;
				default: ret = getRet; break;
				}
			} else {
				ret = 0;
			}
		}
	}

release_buf:
	relRet = sblUsReleaseBuffer(sblBuf);
	if (relRet != 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_SPKG_FS, 1116, relRet);
		if (relRet == SCE_SBL_ERR_INVAL)
			relRet = (int)0x801804D5u;
		else if (relRet == SCE_SBL_ERR_NOT_SUPPORTED)
			relRet = (int)0x801804D6u;
		if (ret == 0)
			return relRet;
	}
	return ret;
}

/* 0x81009ac8 */
int SpkgGroupFsImage::extractFileList(SceUID pupFd)
{
	int ret;

	m_fileListBuf = (char *)g_updaterMalloc((SceSize)m_fileListEntry.unpackedSize);
	if (m_fileListBuf == SCE_NULL) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %llu\n", UPDATER_LOG_TAG_SPKG_FS, 602,
		           m_fileListEntry.unpackedSize);
		return SCE_UPDATER_ERR_NOMEM;
	}

	ret = extractSpkg(pupFd, &m_fileListEntry, m_fileListBuf);
	if (ret != 0) {
		g_updaterFree(m_fileListBuf);
		m_fileListBuf = SCE_NULL;
	}
	return ret;
}

/* 0x81009b40 */
int SpkgGroupFsImage::populateDirectory(SceUID pupFd)
{
	char linePath[256];
	char storagePath[256];
	int nameLen = 0;
	int lineStart = m_fileListOffset;
	int totalLen = (int)m_fileListEntry.unpackedSize;
	int pos = m_fileListOffset;

	while (pos < totalLen) {
		char ch;

		if (nameLen == 0)
			lineStart = pos;

		ch = m_fileListBuf[pos];
		if (ch != ':') {
			linePath[nameLen++] = ch;
			pos = m_fileListOffset + 1;
			m_fileListOffset = pos;
			continue;
		}

		linePath[nameLen] = '\0';
		m_fileListOffset = pos + 3;

		{
			MemFsStat st;
			int isDir = 0;
			char *lastSlash;
			char action;

			sceClibMemset(&st, 0, sizeof(st));
			st.attr = (m_fileListBuf[pos + 3] == '5') ? 262u : 6u;

			if (m_currentDir[0] != '\0') {
				SceSize curLen = sceClibStrnlen(m_currentDir, 0x100u);
				if (sceClibStrncmp(m_currentDir, linePath, curLen) != 0) {
					char *tail = sceClibStrrchr(m_currentDir, '/');
					*tail = '\0';
					tail = sceClibStrrchr(m_currentDir, '/');
					tail[1] = '\0';
					m_fileListOffset = lineStart;
					return 0;
				}
			}

			if (nameLen > 0 && linePath[nameLen - 1] == '/') {
				linePath[nameLen - 1] = '\0';
				isDir = 1;
			}

			lastSlash = sceClibStrrchr(linePath, '/');
			m_fileListOffset = pos + 5;
			action = m_fileListBuf[pos + 5];

			if (action == 'K') {
				if (isDir != 0) {
					const char *dirName = lastSlash + 1;
					SceUInt32 newDirCluster = 0;
					SceUInt64 savedCnt = 0;
					SceUInt64 savedCur = 0;
					SceUInt64 savedHead = 0;
					int ret;

					st.mode = 0x1000u;
					ret = m_memFs.createDirectory(dirName, &st, &newDirCluster);
					if (ret != 0)
						return ret;

					m_memFs.getDirState(&savedCnt, &savedCur, &savedHead);
					m_memFs.setDirState(2uLL, (SceUInt64)newDirCluster, (SceUInt64)newDirCluster);

					if (m_currentDir[0] == '\0')
						sceClibStrncpy(m_currentDir, "/", sizeof(m_currentDir));
					sceClibStrncat(m_currentDir, dirName, sizeof(m_currentDir));
					sceClibStrncat(m_currentDir, "/", sizeof(m_currentDir));

					m_fileListOffset += 2;
					if (m_fileListBuf[m_fileListOffset + 1] == '\n')
						m_fileListOffset++;

					ret = populateDirectory(pupFd);
					if (ret != 0)
						return ret;

					m_memFs.setDirState(savedCnt, savedCur, savedHead);
					pos = m_fileListOffset;
					nameLen = 0;
					continue;
				} else {
					SpkgEntry *first = (SpkgEntry *)m_entries.get(0);
					SceIoStat ioStat;
					int ret;

					st.mode = 0x2000u;
					sceClibStrncpy(storagePath, s_fsMountPathBySpkgType[first->spkgType], sizeof(storagePath));
					sceClibStrncat(storagePath, linePath, sizeof(storagePath));
					ret = sceIoGetstat(storagePath, &ioStat);
					if (ret < 0) {
						updaterLog("ERROR : ");
						updaterLog("sceIoGetstat(%s) : %x\n", storagePath, ret);
						return ret;
					}
					st.size = (SceUInt64)ioStat.st_size;
					ret = m_memFs.addFileFromStorage(lastSlash + 1, storagePath, &st);
					if (ret != 0)
						return ret;

					m_fileListOffset++;
					if (m_fileListBuf[m_fileListOffset + 1] == '\n')
						m_fileListOffset++;
					pos = m_fileListOffset + 1;
					m_fileListOffset = pos;
					nameLen = 0;
					continue;
				}
			} else if (action == 'F') {
				SceUInt32 fileCount = 0u;
				SceUInt32 fileSize = 0u;
				SceUInt32 dataOff = 0u;
				int ret;

				if (m_entries.count() <= m_tarEntryIndex)
					return SCE_UPDATER_ERR_NO_MORE_TAR;

				m_tarArchive.getFileCount(&fileCount);
				if (fileCount == 0u) {
					SpkgEntry *tarEntry = (SpkgEntry *)m_entries.get(m_tarEntryIndex);
					ret = extractSpkg(pupFd, tarEntry, m_extractBuf);
					if (ret != 0)
						return ret;
					m_tarArchive.resetCounts();
					m_tarArchive.parse(m_extractBuf, (SceUInt32)tarEntry->unpackedSize);
				}

				ret = m_tarArchive.findFile(linePath, &fileSize, &dataOff);
				if (ret != 0)
					return ret;

				st.mode = 0x2000u;
				st.size = (SceUInt64)fileSize;
				ret = m_memFs.addFileFromMemory(lastSlash + 1, &st, m_extractBuf + dataOff);
				if (ret != 0)
					return ret;

				if (m_tarArchive.getRemainingFiles() == 0) {
					m_tarArchive.clear();
					m_tarEntryIndex++;
				}

				m_fileListOffset++;
				if (m_fileListBuf[m_fileListOffset + 1] == '\n')
					m_fileListOffset++;
				pos = m_fileListOffset + 1;
				m_fileListOffset = pos;
				nameLen = 0;
				continue;
			}

			pos = m_fileListOffset + 1;
			m_fileListOffset = pos;
			nameLen = 0;
		}
	}
	return 0;
}

/* 0x81009ef8 */
int SpkgGroupFsImage::mapCommitStartError(int target, int sblErr)
{
	if (target == 21) {
		switch (sblErr) {
		case SCE_SBL_ERR_NOT_SUPPORTED: return (int)0x80180721u;
		case SCE_SBL_ERR_INVAL:         return (int)0x80180722u;
		case SCE_SBL_ERR_BUSY:          return (int)0x80180723u;
		case SCE_SBL_ERR_BAD_FORMAT:    return (int)0x80180724u;
		case SCE_SBL_ERR_VERIFY_FAIL:   return (int)0x80180725u;
		case SCE_SBL_ERR_NOMEM:         return (int)0x80180726u;
		case SCE_SBL_ERR_CORRUPT:       return (int)0x80180727u;
		case SCE_SBL_ERR_NOENT:         return (int)0x80180728u;
		default:                        return sblErr;
		}
	}
	if (target == 22) {
		switch (sblErr) {
		case SCE_SBL_ERR_NOT_SUPPORTED: return (int)0x80180731u;
		case SCE_SBL_ERR_INVAL:
		case SCE_SBL_ERR_BUSY:          return (int)0x80180732u;
		case SCE_SBL_ERR_BAD_FORMAT:    return (int)0x80180733u;
		case SCE_SBL_ERR_VERIFY_FAIL:   return (int)0x80180735u;
		case SCE_SBL_ERR_NOMEM:         return (int)0x80180736u;
		case SCE_SBL_ERR_CORRUPT:       return (int)0x80180737u;
		case SCE_SBL_ERR_NOENT:         return (int)0x80180738u;
		default:                        return sblErr;
		}
	}
	return 0;
}

/* 0x8100a064 */
int SpkgGroupFsImage::mapCommitResultError(int target, int sblErr)
{
	SceUInt32 base;

	if (target == 21)
		base = 0x80180740u;
	else if (target == 22)
		base = 0x80180750u;
	else
		return 0;

	switch (sblErr) {
	case SCE_SBL_ERR_INVAL:         return (int)(base + 0x5u);
	case SCE_SBL_ERR_VERSION:       return (int)(base + 0x6u);
	case SCE_SBL_ERR_SAME_VERSION:  return (int)(base + 0x7u);
	case SCE_SBL_ERR_OLDER_VERSION: return sblErr;
	case SCE_SBL_ERR_BAD_FORMAT:    return (int)(base + 0x9u);
	case SCE_SBL_ERR_VERIFY_FAIL:   return (int)(base + 0xAu);
	case SCE_SBL_ERR_NOMEM:         return (int)(base + 0xBu);
	case SCE_SBL_ERR_NOENT:         return (int)(base + 0xCu);
	case SCE_SBL_ERR_CORRUPT:       return (int)(base + 0xDu);
	default:                        return sblErr;
	}
}

/* 0x8100a200 */
int SpkgGroupFsImage::commitPartitionSpkg(SceUID pupFd)
{
	SpkgEntry *first = (SpkgEntry *)m_entries.get(0);
	int target = getTargetType();
	int flags = getInspectFlags();
	void *sblBuf = SCE_NULL;
	int reqId = 0;
	int detailErr = 0;
	int ret;
	int relRet;

	ret = sblUsAllocateBuffer((SceSize)first->fileSize, &sblBuf);
	if (ret != 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %u: %x\n",
		           UPDATER_LOG_TAG_SPKG_FS, 1252, (unsigned int)first->fileSize, ret);
		switch (ret) {
		case SCE_SBL_ERR_INVAL:         ret = (int)0x801804D1u; break;
		case SCE_SBL_ERR_NOMEM:         ret = (int)0x801804D2u; break;
		case SCE_SBL_ERR_NOT_SUPPORTED: ret = (int)0x801804D3u; break;
		default: break;
		}
		sblBuf = SCE_NULL;
		goto release_buf;
	}

	ret = readEntryData(pupFd, first, sblBuf);
	if (ret == 0) {
		int updRet = sblUsUpdateSpackage(target, sblBuf, (SceSize)first->fileSize, flags, &reqId);
		if (updRet != 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %d %u %x : %x\n",
			           UPDATER_LOG_TAG_SPKG_FS, 1277, target,
			           (unsigned int)first->fileSize, flags, updRet);
			ret = mapCommitStartError(target, updRet);
			goto release_buf;
		}

		ret = pollStatus(1, reqId, &detailErr);
		if (ret != 0) {
			if (target == 21) {
				switch (ret) {
				case SCE_SBL_ERR_INVAL: ret = (int)0x80180741u; break;
				case SCE_SBL_ERR_NOENT: ret = (int)0x80180742u; break;
				case SCE_SBL_ERR_NOMEM: ret = (int)0x80180743u; break;
				default: break;
				}
			} else if (target == 22) {
				switch (ret) {
				case SCE_SBL_ERR_INVAL: ret = (int)0x80180751u; break;
				case SCE_SBL_ERR_NOENT: ret = (int)0x80180752u; break;
				case SCE_SBL_ERR_NOMEM: ret = (int)0x80180753u; break;
				default: break;
				}
			} else {
				ret = 0;
			}
		} else if (detailErr != 0) {
			ret = mapCommitResultError(target, detailErr);
		}
	}

release_buf:
	relRet = sblUsReleaseBuffer(sblBuf);
	if (relRet != 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_SPKG_FS, 1298, relRet);
		if (relRet == SCE_SBL_ERR_INVAL)
			relRet = (int)0x801804D5u;
		else if (relRet == SCE_SBL_ERR_NOT_SUPPORTED)
			relRet = (int)0x801804D6u;
		if (ret == 0)
			return relRet;
	}
	return ret;
}

/* 0x8100a488 */
int SpkgGroupFsImage::flushImageAndCommit(SceUID pupFd)
{
	char devPath[128];
	SpkgEntry *first = (SpkgEntry *)m_entries.get(0);
	SceInt64 imageBytes;
	SceUID devFd;
	int ret;

	sceClibStrncpy(devPath, s_fsBlockDevBySpkgType[first->spkgType], sizeof(devPath));
	imageBytes = (SceInt64)m_memFs.getUsedImageSize();

	ret = m_memFs.finalize();
	if (ret != 0)
		return ret;

	devFd = sceIoOpen(devPath, SCE_O_RDWR, 0);
	if (devFd < 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %s : %x\n", UPDATER_LOG_TAG_SPKG_FS, 1163, devPath, devFd);
		return SCE_UPDATER_ERR_OPEN_DEV;
	}

	{
		SceInt64 remain = imageBytes;
		SceUInt8 *cursor = (SceUInt8 *)m_memBlockBase;

		while (remain > 0) {
			SceSize toWrite = (remain > 0x400000) ? 0x400000u : (SceSize)remain;
			SceSize left = toWrite;

			while (left > 0u) {
				SceSSize written = sceIoWrite(devFd, cursor, left);
				if (written < 0) {
					ret = SCE_UPDATER_ERR_WRITE_DEV;
					updaterLog("ERROR : ");
					updaterLog("0x%08x (%d) : %x %u : %x\n",
					           UPDATER_LOG_TAG_SPKG_FS, 1182, devFd, left, (int)written);
					goto close_dev;
				}
				cursor += written;
				m_memBlockBase = cursor;
				left -= (SceSize)written;
			}
			remain -= 0x400000;
		}
	}

close_dev:
	{
		int closeRet = sceIoClose(devFd);
		if (closeRet < 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x : %x\n", UPDATER_LOG_TAG_SPKG_FS, 1207, devFd, closeRet);
			if (ret == 0)
				return SCE_UPDATER_ERR_CLOSE_DEV;
		} else if (ret != 0 || (ret = commitPartitionSpkg(pupFd)) == 0) {
			int freeRet = sceKernelFreeMemBlock(m_memBlockUid);
			if (freeRet < 0) {
				updaterLog("ERROR : ");
				updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_SPKG_FS, 580, freeRet);
			}
		}
	}
	return ret;
}

/* 0x8100a668 */
int SpkgGroupFsImage::executeUpdateTask(UpdateTask *task)
{
	SceUID pupFd = updaterGetActiveParallelOp()->pupFd();
	int ret;

	(void)task;
	ret = extractFileList(pupFd);
	if (ret == 0) {
		ret = parseSerialNumber();
		if (ret == 0) {
			ret = initMemFs();
			if (ret == 0) {
				ret = allocExtractBuffer();
				if (ret == 0) {
					ret = mountPartition();
					if (ret == 0)
						ret = populateDirectory(pupFd);

					if (ret != 0) {
						unmountPartition();
						if (m_extractBuf != SCE_NULL) {
							g_updaterFree(m_extractBuf);
							m_extractBuf = SCE_NULL;
						}
						{
							int freeRet = sceKernelFreeMemBlock(m_memBlockUid);
							if (freeRet < 0) {
								updaterLog("ERROR : ");
								updaterLog("0x%08x (%d) : %x\n",
								           UPDATER_LOG_TAG_SPKG_FS, 580, freeRet);
							}
						}
					} else {
						if (m_extractBuf != SCE_NULL) {
							g_updaterFree(m_extractBuf);
							m_extractBuf = SCE_NULL;
						}
						unmountPartition();
						ret = flushImageAndCommit(pupFd);
					}
				}
			}
		}
	}

	if (m_fileListBuf != SCE_NULL) {
		g_updaterFree(m_fileListBuf);
		m_fileListBuf = SCE_NULL;
	}
	return ret;
}
