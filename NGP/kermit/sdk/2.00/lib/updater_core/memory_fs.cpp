/*
 * NGP/kermit/sdk/2.00/lib/updater_core/memory_fs.cpp
 *
 * Self-contained in-memory FAT12/16/32 image builder (BPB, FSInfo, FATs,
 * 8.3 short name + VFAT LFN entries, cluster allocation, file & dir writers)
 * (0x8100d370..0x8100ffec in manu_updater_peri1.elf).
 */

#include "updater_core_internal.h"

/* Exact Sony invalid FAT filename characters (0x8101D308) */
static const char s_invalidFatChars[] = "\"*:<>?|\x7f";

/* Exact Sony VFAT LFN UTF-16LE slot byte offsets (0x8101DCF8) */
static const SceUInt8 s_lfnCharOffsets[13] = {
	1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30
};

/* 0x8100d390 */
MemoryFileSystem::MemoryFileSystem()
	: m_reserved0(0), m_clusterBuf(SCE_NULL), m_fatBuf(SCE_NULL),
	  m_serialNumber(0), m_reservedSectors(0), m_rootDirSector(0),
	  m_dataStartSector(0), m_sectorsPerFat(0), m_sectorsPerCluster(0),
	  m_clusterCount(0), m_totalSectors(0), m_fatBitsMode(1),
	  m_sectorSize(0), m_clusterSize(0), m_dirEntryCount(0),
	  m_curDirCluster(0), m_dirHeadCluster(0), m_nextFreeCluster(0),
	  m_downgradedFatMode(0), m_imageBase(SCE_NULL),
	  m_imageCapacity(0), m_usedImageSize(0)
{
}

/* 0x8100d370 / 0x8100d37c */
MemoryFileSystem::~MemoryFileSystem()
{
}

SceUInt32 MemoryFileSystem::clusterToByteOffset(SceUInt32 cluster) const
{
	if (cluster == 0u)
		return m_rootDirSector * m_sectorSize;
	if (cluster - 2u >= m_clusterCount)
		return 0u;
	return (m_dataStartSector + m_sectorsPerCluster * (cluster - 2u)) * m_sectorSize;
}

/* 0x8100d694 */
int MemoryFileSystem::writeSectors(const void *src, SceUInt32 startSector, SceUInt32 sectorCount)
{
	SceUInt32 byteOff = startSector * m_sectorSize;
	SceSize byteLen = sectorCount * m_sectorSize;

	if (byteOff > m_imageCapacity || m_imageCapacity < byteOff + byteLen) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %u\n", SCE_UPDATER_ERR_MEMFS_BOUNDS, 1174, byteOff);
		return SCE_UPDATER_ERR_MEMFS_BOUNDS;
	}
	sceClibMemcpy(m_imageBase + byteOff, src, byteLen);
	return 0;
}

/* 0x8100d41c */
int MemoryFileSystem::finalize()
{
	int ret;

	ret = writeSectors(m_fatBuf, m_reservedSectors, m_sectorsPerFat);
	if (ret != 0)
		goto done;

	ret = writeSectors(m_fatBuf, m_reservedSectors + m_sectorsPerFat, m_sectorsPerFat);
	if (ret != 0)
		goto done;

	if (m_fatBitsMode == 256u) {
		if (m_sectorSize > m_imageCapacity ||
		    m_imageCapacity < 2u * m_sectorSize ||
		    m_sectorSize > sizeof(m_sectorBuf)) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %u\n", SCE_UPDATER_ERR_MEMFS_BOUNDS, 1212, m_sectorSize);
			ret = SCE_UPDATER_ERR_MEMFS_BOUNDS;
			goto done;
		}
		sceClibMemcpy(m_sectorBuf, m_imageBase + m_sectorSize, m_sectorSize);

		{
			SceUInt32 freeClusters = (SceUInt32)((SceUInt64)m_clusterCount - m_nextFreeCluster + 1uLL);
			SceUInt32 lastAlloc = (SceUInt32)(m_nextFreeCluster - 1uLL);

			m_sectorBuf[488] = (SceUInt8)(freeClusters & 0xFFu);
			m_sectorBuf[489] = (SceUInt8)((freeClusters >> 8) & 0xFFu);
			m_sectorBuf[490] = (SceUInt8)((freeClusters >> 16) & 0xFFu);
			m_sectorBuf[491] = (SceUInt8)((freeClusters >> 24) & 0xFFu);
			m_sectorBuf[492] = (SceUInt8)(lastAlloc & 0xFFu);
			m_sectorBuf[493] = (SceUInt8)((lastAlloc >> 8) & 0xFFu);
			m_sectorBuf[494] = (SceUInt8)((lastAlloc >> 16) & 0xFFu);
			m_sectorBuf[495] = (SceUInt8)((lastAlloc >> 24) & 0xFFu);
		}

		ret = writeSectors(m_sectorBuf, 1u, 1u);
		if (ret != 0)
			goto done;
		ret = writeSectors(m_sectorBuf, 7u, 1u);
	}

done:
	g_updaterFree(m_clusterBuf);
	g_updaterFree(m_fatBuf);
	return ret;
}

/* 0x8100d6f0 */
int MemoryFileSystem::formatImage(SceUInt32 sectorSize, SceUInt32 clusterSize, SceInt64 volumeSize,
                                  const char *volumeLabel)
{
	SceUInt32 totalSectors = (SceUInt32)((SceUInt64)volumeSize / sectorSize);
	SceUInt32 estClusters = (SceUInt32)((SceUInt64)volumeSize / clusterSize);
	SceUInt32 fatMode;
	SceUInt32 rsvdSectors;
	SceUInt32 rootDirBytes;
	SceUInt32 rootDirSectors;
	SceUInt32 spc;
	SceUInt32 spf;
	SceUInt32 clusters;
	SceUInt32 curSec;
	int fatCopy;

	m_totalSectors = totalSectors;
	if (estClusters <= 0xFF4u)
		fatMode = 1u;
	else if (estClusters <= 0xFFF4u)
		fatMode = 16u;
	else
		fatMode = 256u;
	m_fatBitsMode = fatMode;

	for (;;) {
		SceUInt32 rawSpf;
		SceUInt32 preDataSectors;
		SceUInt32 alignedPreData;

		if (fatMode == 1u) {
			rsvdSectors = 2u;
			rootDirBytes = 0x4000u;
			rawSpf = (sectorSize + 2u + ((3u * estClusters + 1u) >> 1)) / sectorSize;
		} else if (fatMode == 16u) {
			rsvdSectors = 2u;
			rootDirBytes = 0x4000u;
			rawSpf = ((sectorSize - 1u) + 2u * (estClusters + 2u)) / sectorSize;
		} else if (fatMode == 256u) {
			rsvdSectors = 32u;
			rootDirBytes = 0u;
			rawSpf = ((sectorSize - 1u) + 4u * (estClusters + 2u)) / sectorSize;
		} else {
			return -1;
		}

		rootDirSectors = rootDirBytes / sectorSize;
		spc = clusterSize / sectorSize;
		m_sectorsPerCluster = spc;

		preDataSectors = rsvdSectors + 2u * rawSpf + rootDirSectors;
		alignedPreData = (preDataSectors + spc - 1u) & ~(spc - 1u);
		spf = rawSpf + ((alignedPreData - preDataSectors) >> 1);
		clusters = (totalSectors - rsvdSectors - 2u * spf - rootDirSectors) / spc;

		if ((clusters > 0xFF4u || fatMode != 16u) &&
		    (clusters > 0xFFF4u || fatMode != 256u)) {
			break;
		}

		if (m_downgradedFatMode != 0u) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x\n", SCE_UPDATER_ERR_MEMFS_CLUSTER, 489,
			           SCE_UPDATER_ERR_MEMFS_CLUSTER);
			return SCE_UPDATER_ERR_MEMFS_CLUSTER;
		}
		m_downgradedFatMode = fatMode;
		fatMode >>= 4;
		m_fatBitsMode = fatMode;
		estClusters = clusters;
	}

	m_clusterCount = clusters;

	/* Build boot sector (BPB) */
	sceClibMemset(m_sectorBuf, 0, sizeof(m_sectorBuf));
	m_sectorBuf[0] = 0xEBu;
	m_sectorBuf[1] = 0xFEu;
	m_sectorBuf[2] = 0x90u;
	sceClibMemcpy(&m_sectorBuf[3], "SCEI       ", 8u);
	m_sectorBuf[11] = (SceUInt8)(sectorSize & 0xFFu);
	m_sectorBuf[12] = (SceUInt8)((sectorSize >> 8) & 0xFFu);
	m_sectorBuf[13] = (SceUInt8)m_sectorsPerCluster;
	m_sectorBuf[14] = (SceUInt8)rsvdSectors;
	m_sectorBuf[15] = 0u;
	m_sectorBuf[16] = 2u; /* NumFATs */
	m_sectorBuf[17] = 0u;
	m_sectorBuf[18] = (fatMode == 256u) ? 0u : 2u; /* 512 root entries = 0x0200 */
	if (totalSectors >= 0x10000u) {
		m_sectorBuf[32] = (SceUInt8)(totalSectors & 0xFFu);
		m_sectorBuf[33] = (SceUInt8)((totalSectors >> 8) & 0xFFu);
		m_sectorBuf[34] = (SceUInt8)((totalSectors >> 16) & 0xFFu);
		m_sectorBuf[35] = (SceUInt8)((totalSectors >> 24) & 0xFFu);
	} else {
		m_sectorBuf[19] = (SceUInt8)(totalSectors & 0xFFu);
		m_sectorBuf[20] = (SceUInt8)((totalSectors >> 8) & 0xFFu);
	}
	m_sectorBuf[21] = 0xF8u;
	m_sectorBuf[24] = 63u;
	m_sectorBuf[25] = 0u;
	m_sectorBuf[26] = 0xFFu;
	m_sectorBuf[27] = 0u;

	if (fatMode == 256u) {
		m_sectorBuf[36] = (SceUInt8)(spf & 0xFFu);
		m_sectorBuf[37] = (SceUInt8)((spf >> 8) & 0xFFu);
		m_sectorBuf[38] = (SceUInt8)((spf >> 16) & 0xFFu);
		m_sectorBuf[39] = (SceUInt8)((spf >> 24) & 0xFFu);
		m_sectorBuf[44] = 2u; /* RootClus */
		m_sectorBuf[48] = 1u; /* FSInfo */
		m_sectorBuf[50] = 6u; /* BkBootSec */
		m_sectorBuf[64] = 0x80u;
		m_sectorBuf[66] = 0x29u;
		m_sectorBuf[67] = (SceUInt8)(m_serialNumber & 0xFFu);
		m_sectorBuf[68] = (SceUInt8)((m_serialNumber >> 8) & 0xFFu);
		m_sectorBuf[69] = (SceUInt8)((m_serialNumber >> 16) & 0xFFu);
		m_sectorBuf[70] = (SceUInt8)((m_serialNumber >> 24) & 0xFFu);
		sceClibMemcpy(&m_sectorBuf[71], "NO NAME    FAT32   ", 19u);
		if (volumeLabel != SCE_NULL) {
			sceClibMemset(&m_sectorBuf[71], ' ', 11u);
			sceClibStrncpy((char *)&m_sectorBuf[71], volumeLabel, 11u);
		}
	} else {
		const char *fsTag = (fatMode == 1u) ? "NO NAME    FAT12   " : "NO NAME    FAT16   ";
		m_sectorBuf[22] = (SceUInt8)(spf & 0xFFu);
		m_sectorBuf[23] = (SceUInt8)((spf >> 8) & 0xFFu);
		m_sectorBuf[36] = 0x80u;
		m_sectorBuf[38] = 0x29u;
		m_sectorBuf[39] = (SceUInt8)(m_serialNumber & 0xFFu);
		m_sectorBuf[40] = (SceUInt8)((m_serialNumber >> 8) & 0xFFu);
		m_sectorBuf[41] = (SceUInt8)((m_serialNumber >> 16) & 0xFFu);
		m_sectorBuf[42] = (SceUInt8)((m_serialNumber >> 24) & 0xFFu);
		sceClibMemcpy(&m_sectorBuf[43], fsTag, 19u);
		if (volumeLabel != SCE_NULL) {
			sceClibMemset(&m_sectorBuf[43], ' ', 11u);
			sceClibStrncpy((char *)&m_sectorBuf[43], volumeLabel, 11u);
		}
	}
	m_sectorBuf[510] = 0x55u;
	m_sectorBuf[511] = 0xAAu;
	m_reservedSectors = rsvdSectors;
	m_sectorsPerFat = spf;

	{
		int wret = writeSectors(m_sectorBuf, 0u, 1u);
		if (wret != 0)
			return wret;
		if (fatMode == 256u) {
			wret = writeSectors(m_sectorBuf, 6u, 1u);
			if (wret != 0)
				return wret;
		}
	}

	/* Initialize both FAT copies */
	curSec = rsvdSectors;
	for (fatCopy = 0; fatCopy < 2; fatCopy++) {
		SceUInt32 s;
		int wret;

		sceClibMemset(m_sectorBuf, 0, sizeof(m_sectorBuf));
		if (fatMode == 256u) {
			m_sectorBuf[0] = 0xF8u;
			m_sectorBuf[1] = 0xFFu;
			m_sectorBuf[2] = 0xFFu;
			m_sectorBuf[3] = 0xFFu;
			m_sectorBuf[4] = 0xFFu;
			m_sectorBuf[5] = 0xFFu;
			m_sectorBuf[6] = 0xFFu;
			m_sectorBuf[7] = 0xFFu;
			m_sectorBuf[8] = 0xFFu;
			m_sectorBuf[9] = 0xFFu;
			m_sectorBuf[10] = 0xFFu;
			m_sectorBuf[11] = 0x0Fu;
		} else {
			m_sectorBuf[0] = 0xF8u;
			m_sectorBuf[1] = 0xFFu;
			m_sectorBuf[2] = 0xFFu;
			m_sectorBuf[3] = (fatMode == 1u) ? 0x00u : 0xFFu;
		}

		wret = writeSectors(m_sectorBuf, curSec, 1u);
		if (wret != 0)
			return wret;
		curSec++;

		sceClibMemset(m_sectorBuf, 0, sizeof(m_sectorBuf));
		for (s = 1u; s < spf; s++) {
			wret = writeSectors(m_sectorBuf, curSec, 1u);
			if (wret != 0)
				return wret;
			curSec++;
		}
	}

	m_rootDirSector = curSec;
	m_dataStartSector = curSec + rootDirSectors;

	/* Zero root directory sectors */
	{
		SceUInt32 clearCount = (fatMode == 256u) ? (SceUInt8)m_sectorsPerCluster : (SceUInt8)rootDirSectors;
		SceUInt32 s;
		for (s = 0; s < clearCount; s++) {
			int wret = writeSectors(m_sectorBuf, curSec + s, 1u);
			if (wret != 0)
				return wret;
		}
	}

	/* Write FAT32 FSInfo & backup FSInfo */
	if (fatMode == 256u) {
		SceUInt32 freeMinus1 = clusters - 1u;
		int wret;

		m_sectorBuf[0] = 'R';
		m_sectorBuf[1] = 'R';
		m_sectorBuf[2] = 'a';
		m_sectorBuf[3] = 'A';
		m_sectorBuf[484] = 'r';
		m_sectorBuf[485] = 'r';
		m_sectorBuf[486] = 'A';
		m_sectorBuf[487] = 'a';
		m_sectorBuf[488] = (SceUInt8)(freeMinus1 & 0xFFu);
		m_sectorBuf[489] = (SceUInt8)((freeMinus1 >> 8) & 0xFFu);
		m_sectorBuf[490] = (SceUInt8)((freeMinus1 >> 16) & 0xFFu);
		m_sectorBuf[491] = (SceUInt8)((freeMinus1 >> 24) & 0xFFu);
		m_sectorBuf[492] = 0xFFu;
		m_sectorBuf[493] = 0xFFu;
		m_sectorBuf[494] = 0xFFu;
		m_sectorBuf[495] = 0xFFu;
		m_sectorBuf[510] = 0x55u;
		m_sectorBuf[511] = 0xAAu;

		wret = writeSectors(m_sectorBuf, 1u, 1u);
		if (wret < 0)
			return wret;
		wret = writeSectors(m_sectorBuf, 7u, 1u);
		return (wret < 0) ? wret : 0;
	}

	return 0;
}

/* 0x8100df74 */
int MemoryFileSystem::initialize(SceUInt32 sectorSize, SceUInt32 clusterSize, SceInt64 volumeSize,
                                 const char *volumeLabel, SceUInt32 serialNumber, void *imageBase)
{
	int ret;

	m_imageBase = (SceUInt8 *)imageBase;
	m_serialNumber = serialNumber;
	m_sectorSize = sectorSize;
	m_clusterSize = clusterSize;
	m_imageCapacity = (SceUInt32)volumeSize;

	ret = formatImage(sectorSize, clusterSize, volumeSize, volumeLabel);
	if (ret != 0)
		return ret;

	m_clusterBuf = (SceUInt8 *)g_updaterMalloc(clusterSize);
	if (m_clusterBuf == SCE_NULL) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %u\n", SCE_UPDATER_ERR_NOMEM, 266, clusterSize);
		return SCE_UPDATER_ERR_NOMEM;
	}

	m_fatBuf = (SceUInt8 *)g_updaterMalloc(m_sectorsPerFat * m_sectorSize);
	if (m_fatBuf == SCE_NULL) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %u * %u\n", SCE_UPDATER_ERR_NOMEM, 274,
		           m_sectorsPerFat, m_sectorSize);
		return SCE_UPDATER_ERR_NOMEM;
	}

	{
		SceUInt32 fatOff = m_reservedSectors * m_sectorSize;
		SceSize fatBytes = m_sectorsPerFat * m_sectorSize;
		if (fatOff > m_imageCapacity || m_imageCapacity < fatOff + fatBytes) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %u\n", SCE_UPDATER_ERR_MEMFS_BOUNDS, 1212, fatOff);
		} else {
			sceClibMemcpy(m_fatBuf, m_imageBase + fatOff, fatBytes);
			if (fatBytes == (SceSize)-1)
				return -1;
		}
	}

	m_dirHeadCluster = 0uLL;
	m_nextFreeCluster = 3uLL;
	m_dirEntryCount = 0uLL;
	return 0;
}

/* 0x8100e0c8 */
SceUInt32 MemoryFileSystem::readFatEntry(SceUInt32 cluster)
{
	switch (m_fatBitsMode) {
	case 1u: {
		SceUInt32 bytePos = cluster + (cluster >> 1);
		SceUInt32 sec0 = m_sectorSize * (bytePos / m_sectorSize);
		SceUInt32 sec1 = m_sectorSize * ((bytePos + 1u) / m_sectorSize);
		SceUInt32 lo = m_fatBuf[sec0 + (bytePos & (m_sectorSize - 1u))];
		SceUInt32 hi = m_fatBuf[sec1 + ((bytePos + 1u) & (m_sectorSize - 1u))];
		SceUInt32 val = lo | (hi << 8);
		return ((cluster & 1u) != 0u) ? (val >> 4) : (val & 0xFFFu);
	}
	case 16u: {
		SceUInt32 off = ((m_sectorSize - 1u) & (2u * cluster)) +
		                m_sectorSize * (cluster / (m_sectorSize >> 1));
		return (SceUInt32)m_fatBuf[off] | ((SceUInt32)m_fatBuf[off + 1u] << 8);
	}
	case 256u: {
		SceUInt32 off = ((m_sectorSize - 1u) & (4u * cluster)) +
		                m_sectorSize * (cluster / (m_sectorSize >> 2));
		return ((SceUInt32)m_fatBuf[off] |
		        ((SceUInt32)m_fatBuf[off + 1u] << 8) |
		        ((SceUInt32)m_fatBuf[off + 2u] << 16) |
		        ((SceUInt32)m_fatBuf[off + 3u] << 24)) & 0x0FFFFFFFu;
	}
	default:
		return (SceUInt32)-1;
	}
}

/* 0x8100ebc0 */
int MemoryFileSystem::writeFatEntry(SceUInt32 cluster, SceUInt32 value)
{
	if (m_fatBitsMode == 1u) {
		SceUInt32 v = (value == 0x0FFFFFFFu) ? 0xFFFu : value;
		SceUInt32 bytePos = cluster + (cluster >> 1);
		SceUInt32 sec0 = m_sectorSize * (bytePos / m_sectorSize);
		SceUInt32 sec1 = m_sectorSize * ((bytePos + 1u) / m_sectorSize);
		SceUInt32 idx0 = sec0 + (bytePos & (m_sectorSize - 1u));
		SceUInt32 idx1 = sec1 + ((bytePos + 1u) & (m_sectorSize - 1u));

		if ((cluster & 1u) != 0u) {
			m_fatBuf[idx0] = (SceUInt8)((m_fatBuf[idx0] & 0x0Fu) | ((v & 0x0Fu) << 4));
			m_fatBuf[idx1] = (SceUInt8)((v >> 4) & 0xFFu);
		} else {
			m_fatBuf[idx0] = (SceUInt8)(v & 0xFFu);
			m_fatBuf[idx1] = (SceUInt8)((m_fatBuf[idx1] & 0xF0u) | ((v >> 8) & 0x0Fu));
		}
		return 0;
	}
	if (m_fatBitsMode == 16u) {
		SceUInt32 v = (value == 0x0FFFFFFFu) ? 0xFFFFu : value;
		SceUInt32 off = ((m_sectorSize - 1u) & (2u * cluster)) +
		                m_sectorSize * (cluster / (m_sectorSize >> 1));
		m_fatBuf[off] = (SceUInt8)(v & 0xFFu);
		m_fatBuf[off + 1u] = (SceUInt8)((v >> 8) & 0xFFu);
		return 0;
	}
	if (m_fatBitsMode == 256u) {
		SceUInt32 off = ((m_sectorSize - 1u) & (4u * cluster)) +
		                m_sectorSize * (cluster / (m_sectorSize >> 2));
		m_fatBuf[off] = (SceUInt8)(value & 0xFFu);
		m_fatBuf[off + 1u] = (SceUInt8)((value >> 8) & 0xFFu);
		m_fatBuf[off + 2u] = (SceUInt8)((value >> 16) & 0xFFu);
		m_fatBuf[off + 3u] = (SceUInt8)((value >> 24) & 0xFFu);
		return 0;
	}
	return -1;
}

/* 0x8100e1ac */
int MemoryFileSystem::shortNameExists(const void *shortName11)
{
	SceUInt32 curCluster = (SceUInt32)m_dirHeadCluster;

	for (;;) {
		SceUInt32 byteOff = clusterToByteOffset(curCluster);
		SceSize clusterBytes = m_sectorsPerCluster * m_sectorSize;
		SceUInt8 *p;
		SceUInt8 *end;
		SceUInt32 nextCluster;

		if (m_imageCapacity < byteOff ||
		    m_imageCapacity < byteOff + clusterBytes ||
		    m_clusterSize < clusterBytes) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %u\n", SCE_UPDATER_ERR_MEMFS_BOUNDS, 1212, byteOff);
			return SCE_UPDATER_ERR_MEMFS_BOUNDS;
		}
		sceClibMemcpy(m_clusterBuf, m_imageBase + byteOff, clusterBytes);

		p = m_clusterBuf;
		end = m_clusterBuf + clusterBytes;
		while (p < end) {
			if (p[0] == 0u)
				return 0;
			if (p[0] != 0xE5u && (p[11] & 0x0Fu) != 0x0Fu) {
				if (sceClibMemcmp(shortName11, p, 11u) == 0)
					return 1;
			}
			p += 32;
		}

		nextCluster = readFatEntry(curCluster);
		if (m_fatBitsMode == 16u) {
			if (nextCluster > 0xFFF7u)
				return 0;
		} else if (m_fatBitsMode == 256u) {
			if (nextCluster > 0x0FFFFFF7u)
				return 0;
		} else if (m_fatBitsMode == 1u) {
			if (nextCluster > 0xFF7u)
				return 0;
		}
		curCluster = nextCluster;
	}
}

/* 0x8100e510 */
int MemoryFileSystem::buildShortAndLongName(const char *name, int *outLfnLen)
{
	SceSize len = sceClibStrnlen(name, 0x100u);
	SceSize i;
	int trimmedEnd;
	int trimmedLen;
	int startIdx = 0;
	int hadLeadTrim = 0;
	int dotPos;
	int baseEnd;
	int outPos = 0;
	int limit = 8;
	int needTilde = 0;
	int hadLower = 0;

	if (len > 0xFFu) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d)\n", SCE_UPDATER_ERR_MEMFS_NAME_LEN, 1252);
		return SCE_UPDATER_ERR_MEMFS_NAME_LEN;
	}

	for (i = 0; i < len; i++) {
		SceUInt8 c = (SceUInt8)name[i];
		if ((c & 0x80u) == 0u && sceClibStrchr(s_invalidFatChars, (int)c) != SCE_NULL) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d)\n", SCE_UPDATER_ERR_MEMFS_NAME_CHAR, 1265);
			return SCE_UPDATER_ERR_MEMFS_NAME_CHAR;
		}
		if ((sceClibLookCtypeTable((char)c) & 0x97u) == 0u) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d)\n", SCE_UPDATER_ERR_MEMFS_NAME_CHAR, 1270);
			return SCE_UPDATER_ERR_MEMFS_NAME_CHAR;
		}
		m_lfnChars[i] = c;
	}

	trimmedEnd = (int)len - 1;
	while (trimmedEnd >= 0 && (m_lfnChars[trimmedEnd] == ' ' || m_lfnChars[trimmedEnd] == '.'))
		trimmedEnd--;

	if (trimmedEnd == 0 && (len > 0u) && (m_lfnChars[0] == ' ' || m_lfnChars[0] == '.')) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d)\n", SCE_UPDATER_ERR_MEMFS_NAME_EMPTY, 1286);
		return SCE_UPDATER_ERR_MEMFS_NAME_EMPTY;
	}

	trimmedLen = trimmedEnd + 1;
	m_lfnChars[trimmedLen] = 0u;
	*outLfnLen = trimmedLen + 1;

	sceClibMemset(m_shortName, ' ', 11u);
	if (m_lfnChars[0] == '.' || m_lfnChars[0] == ' ') {
		hadLeadTrim = 1;
		while (m_lfnChars[startIdx] == '.' || m_lfnChars[startIdx] == ' ')
			startIdx++;
	}

	dotPos = trimmedEnd - 1;
	while (dotPos >= startIdx && m_lfnChars[dotPos] != '.')
		dotPos--;

	baseEnd = (dotPos > startIdx) ? dotPos : trimmedLen;

	{
		int srcIdx = startIdx;
		int segEnd = baseEnd;

		for (;;) {
			while (outPos < limit && srcIdx < segEnd) {
				SceUInt16 ch = m_lfnChars[srcIdx++];
				if (ch == ' ' || ch == '.')
					continue;
				if (sceClibStrchr("+,;=[]", (int)ch) != SCE_NULL) {
					m_shortName[outPos++] = '_';
					needTilde = 1;
				} else if (ch >= 'a' && ch <= 'z') {
					m_shortName[outPos++] = (SceUInt8)(ch - 32u);
					hadLower = 1;
				} else {
					m_shortName[outPos++] = (SceUInt8)ch;
				}
			}
			if (srcIdx < segEnd)
				needTilde = 1;
			if (limit == 11 || segEnd == trimmedLen)
				break;
			dotPos++;
			outPos = limit;
			segEnd = trimmedLen;
			srcIdx = dotPos;
			limit = 11;
		}
	}

	if (needTilde != 0) {
		int tildePos = 6;
		int k;

		for (k = 0; k < 6; k++) {
			if (m_shortName[k] == ' ') {
				tildePos = k;
				break;
			}
		}

		m_shortName[tildePos] = '~';
		for (k = 1; k <= 9; k++) {
			m_shortName[tildePos + 1] = (SceUInt8)('0' + k);
			if (shortNameExists(m_shortName) == 0)
				return hadLeadTrim | needTilde | hadLower;
		}

		if (tildePos == 6)
			tildePos = 5;
		m_shortName[tildePos] = '~';
		for (k = 10; ; k++) {
			m_shortName[tildePos + 1] = (SceUInt8)('0' + (k / 10));
			m_shortName[tildePos + 2] = (SceUInt8)('0' + (k % 10));
			if (shortNameExists(m_shortName) == 0)
				break;
		}
	}

	return hadLeadTrim | needTilde | hadLower;
}

/* 0x8100ed34 */
SceUInt32 MemoryFileSystem::allocateCluster(int *outError)
{
	SceUInt32 clus = (SceUInt32)m_nextFreeCluster;
	SceUInt32 byteOff;

	writeFatEntry(clus, 0x0FFFFFFFu);
	sceClibMemset(m_clusterBuf, 0, m_clusterSize);

	byteOff = clusterToByteOffset(clus);
	if (byteOff > m_imageCapacity || m_imageCapacity < byteOff + m_clusterSize) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %u\n", SCE_UPDATER_ERR_MEMFS_BOUNDS, 1699, byteOff);
		*outError = SCE_UPDATER_ERR_MEMFS_BOUNDS;
		return 0u;
	}

	sceClibMemcpy(m_imageBase + byteOff, m_clusterBuf, m_clusterSize);
	m_nextFreeCluster++;
	return clus;
}

static SceUInt8 computeShortNameChecksum(const SceUInt8 shortName[11])
{
	SceUInt8 sum = 0u;
	int i;

	for (i = 0; i < 11; i++)
		sum = (SceUInt8)(((sum & 1u) ? 0x80u : 0u) + (sum >> 1) + shortName[i]);
	return sum;
}

static void writeLfnChunk(SceUInt8 *slot, SceUInt8 seq, SceUInt8 checksum,
                          const SceUInt16 *chars, int baseIdx, int totalLen)
{
	int i;

	slot[0] = seq;
	slot[11] = 0x0Fu;
	slot[12] = 0u;
	slot[13] = checksum;
	slot[26] = 0u;
	slot[27] = 0u;

	for (i = 0; i < 13; i++) {
		int idx = baseIdx + i;
		SceUInt16 ch = (idx < totalLen) ? chars[idx] : 0xFFFFu;
		SceUInt8 off = s_lfnCharOffsets[i];
		slot[off] = (SceUInt8)(ch & 0xFFu);
		slot[off + 1u] = (SceUInt8)((ch >> 8) & 0xFFu);
	}
}

/* 0x8100edf0 */
int MemoryFileSystem::writeDirEntries(const char *name, const MemFsStat *st, int needLfn, int lfnLen,
                                      SceUInt32 timestamp, SceUInt32 firstCluster)
{
	int lfnSlots = (needLfn != 0) ? ((lfnLen + 12) / 13) : 0;
	int totalSlots = lfnSlots + 1;
	SceUInt32 maxSlotsPerCluster = m_clusterSize >> 5;
	SceUInt64 startEntryIdx = m_dirEntryCount;
	SceUInt32 nextDirClus = 0u;
	int slotsInFirstCluster = totalSlots;
	int overflowSlots = 0;
	SceUInt8 *dst = m_clusterBuf;

	if (startEntryIdx + (SceUInt64)totalSlots > (SceUInt64)maxSlotsPerCluster) {
		int diff = (int)startEntryIdx - (int)maxSlotsPerCluster;
		overflowSlots = diff + totalSlots;
		slotsInFirstCluster = -diff;
		if (overflowSlots != 0) {
			int allocErr = 0;
			if (m_nextFreeCluster >= (SceUInt64)(m_clusterCount + 2u)) {
				updaterLog("ERROR : ");
				updaterLog("0x%08x (%d) : %llu\n >= (%u + 2)",
				           SCE_UPDATER_ERR_MEMFS_NOSPACE, 1679, m_nextFreeCluster, m_clusterCount);
				nextDirClus = 0u;
			} else {
				nextDirClus = allocateCluster(&allocErr);
			}
			writeFatEntry((SceUInt32)m_curDirCluster, nextDirClus);
			if (diff >= 0) {
				m_curDirCluster = (SceUInt64)nextDirClus;
				m_dirEntryCount = 0uLL;
				startEntryIdx = 0uLL;
				slotsInFirstCluster = totalSlots;
				overflowSlots = 0;
			}
		}
	}

	if (needLfn != 0) {
		SceUInt8 checksum = computeShortNameChecksum(m_shortName);
		int seq = lfnSlots;
		int writtenInCur = 0;

		while (seq > 0) {
			SceUInt8 ord = (seq == lfnSlots) ? (SceUInt8)(seq | 0x40) : (SceUInt8)seq;
			writeLfnChunk(dst, ord, checksum, m_lfnChars, (seq - 1) * 13, lfnLen);
			dst += 32;
			m_dirEntryCount++;
			writtenInCur++;
			seq--;

			if (overflowSlots != 0 && writtenInCur == slotsInFirstCluster) {
				SceUInt32 byteOff = clusterToByteOffset((SceUInt32)m_curDirCluster) +
				                    (SceUInt32)(32uLL * startEntryIdx);
				if (byteOff > m_imageCapacity ||
				    m_imageCapacity < byteOff + (SceUInt32)(32 * slotsInFirstCluster)) {
					updaterLog("ERROR : ");
					updaterLog("0x%08x (%d) : %u\n", SCE_UPDATER_ERR_MEMFS_BOUNDS, 1844, byteOff);
					return SCE_UPDATER_ERR_MEMFS_BOUNDS;
				}
				if (byteOff == 0u) {
					updaterLog("ERROR : ");
					updaterLog("0x%08x (%d) : %u\n", SCE_UPDATER_ERR_MEMFS_BOUNDS, 1848, 0u);
					return SCE_UPDATER_ERR_MEMFS_BOUNDS;
				}
				sceClibMemcpy(m_imageBase + byteOff, m_clusterBuf, (SceSize)(32 * slotsInFirstCluster));
				m_dirEntryCount = 0uLL;
				m_curDirCluster = (SceUInt64)nextDirClus;
				startEntryIdx = 0uLL;
				overflowSlots = 0;
				dst = m_clusterBuf;
			}
		}
	}

	/* Write 8.3 short directory entry */
	sceClibMemset(dst, 0, 32u);
	sceClibMemcpy(dst, m_shortName, 11u);
	{
		SceUInt32 ftype = st->mode & 0xF000u;
		if (ftype == 0x1000u) {
			if (st->attr == 6u) {
				dst[11] = 0x16u;
			} else if (st->attr == 262u) {
				dst[11] = 0x14u;
			} else {
				updaterLog("ERROR : ");
				updaterLog("0x%08x (%d) : %s (%o)\n",
				           SCE_UPDATER_ERR_MEMFS_DIR_ATTR, 2027, name, st->mode);
				return SCE_UPDATER_ERR_MEMFS_DIR_ATTR;
			}
		} else if (ftype == 0x2000u) {
			SceUInt32 sz = (SceUInt32)st->size;
			if (st->attr == 6u) {
				dst[11] = 0x26u;
			} else if (st->attr == 262u) {
				dst[11] = 0x24u;
			} else {
				updaterLog("ERROR : ");
				updaterLog("0x%08x (%d) : %s (%o)\n",
				           SCE_UPDATER_ERR_MEMFS_FILE_ATTR, 2041, name, st->mode);
				return SCE_UPDATER_ERR_MEMFS_FILE_ATTR;
			}
			dst[28] = (SceUInt8)(sz & 0xFFu);
			dst[29] = (SceUInt8)((sz >> 8) & 0xFFu);
			dst[30] = (SceUInt8)((sz >> 16) & 0xFFu);
			dst[31] = (SceUInt8)((sz >> 24) & 0xFFu);
		} else {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %s\n", SCE_UPDATER_ERR_MEMFS_TYPE, 2047, name);
			return SCE_UPDATER_ERR_MEMFS_TYPE;
		}
	}

	(void)timestamp;
	dst[14] = (SceUInt8)(m_serialNumber & 0xFFu);
	dst[15] = (SceUInt8)((m_serialNumber >> 8) & 0xFFu);
	dst[16] = (SceUInt8)((m_serialNumber >> 16) & 0xFFu);
	dst[17] = (SceUInt8)((m_serialNumber >> 24) & 0xFFu);
	dst[20] = (SceUInt8)((firstCluster >> 16) & 0xFFu);
	dst[21] = (SceUInt8)((firstCluster >> 24) & 0xFFu);
	dst[22] = (SceUInt8)(m_serialNumber & 0xFFu);
	dst[23] = (SceUInt8)((m_serialNumber >> 8) & 0xFFu);
	dst[24] = (SceUInt8)((m_serialNumber >> 16) & 0xFFu);
	dst[25] = (SceUInt8)((m_serialNumber >> 24) & 0xFFu);
	dst[26] = (SceUInt8)(firstCluster & 0xFFu);
	dst[27] = (SceUInt8)((firstCluster >> 8) & 0xFFu);

	m_dirEntryCount++;

	{
		SceUInt32 byteOff = clusterToByteOffset((SceUInt32)m_curDirCluster) +
		                    (SceUInt32)(32uLL * startEntryIdx);
		SceUInt32 numEntries = (SceUInt32)(m_dirEntryCount - startEntryIdx);
		SceSize writeBytes = numEntries * 32u;

		if (byteOff > m_imageCapacity || m_imageCapacity < byteOff + writeBytes) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %u\n", SCE_UPDATER_ERR_MEMFS_BOUNDS, 2073, byteOff);
			return SCE_UPDATER_ERR_MEMFS_BOUNDS;
		}
		sceClibMemcpy(m_imageBase + byteOff, m_clusterBuf, writeBytes);
	}
	return 0;
}

/* 0x8100f710 */
int MemoryFileSystem::addFileFromMemory(const char *name, const MemFsStat *st, const void *data)
{
	int lfnLen = 0;
	int needLfn;
	int allocErr = 0;
	SceUInt32 firstClus;
	SceUInt32 curClus;
	SceUInt32 fileSize;
	SceUInt32 totalClus;
	SceUInt32 idx;
	const SceUInt8 *src = (const SceUInt8 *)data;
	int ret;

	needLfn = buildShortAndLongName(name, &lfnLen);
	if (needLfn < 0)
		return needLfn;

	if (m_nextFreeCluster >= (SceUInt64)(m_clusterCount + 2u)) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %llu\n >= (%u + 2)",
		           SCE_UPDATER_ERR_MEMFS_NOSPACE, 1679, m_nextFreeCluster, m_clusterCount);
		return SCE_UPDATER_ERR_MEMFS_NOSPACE;
	}

	firstClus = allocateCluster(&allocErr);
	if (allocErr != 0)
		return allocErr;

	ret = writeDirEntries(name, st, needLfn, lfnLen, m_serialNumber, firstClus);
	if (ret != 0)
		return ret;

	fileSize = (SceUInt32)st->size;
	if (fileSize == 0u)
		return 0;

	totalClus = (fileSize + m_clusterSize - 1u) / m_clusterSize;
	curClus = firstClus;

	for (idx = 0; idx < totalClus; idx++) {
		SceUInt32 byteOff = clusterToByteOffset(curClus);
		SceSize copyLen = (fileSize < m_clusterSize) ? fileSize : m_clusterSize;
		SceUInt32 endPos;

		if (m_imageCapacity < byteOff) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %u\n", SCE_UPDATER_ERR_MEMFS_BOUNDS, 964, byteOff);
			return SCE_UPDATER_ERR_MEMFS_BOUNDS;
		}
		if (byteOff == 0u) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %u\n", SCE_UPDATER_ERR_MEMFS_BOUNDS, 968, 0u);
			return SCE_UPDATER_ERR_MEMFS_BOUNDS;
		}
		if (m_imageCapacity < byteOff + copyLen) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %u\n", SCE_UPDATER_ERR_MEMFS_BOUNDS, 979, byteOff);
			return SCE_UPDATER_ERR_MEMFS_BOUNDS;
		}

		sceClibMemcpy(m_imageBase + byteOff, src, copyLen);
		endPos = byteOff + m_clusterSize;
		if ((endPos % m_clusterSize) != 0u)
			m_usedImageSize = (SceUInt64)((endPos / m_clusterSize) + 1u) * (SceUInt64)m_clusterSize;
		else
			m_usedImageSize = (SceUInt64)endPos;

		if (idx + 1u == totalClus)
			return 0;

		{
			int nextErr = 0;
			SceUInt32 nextClus;
			if (m_nextFreeCluster >= (SceUInt64)(m_clusterCount + 2u)) {
				updaterLog("ERROR : ");
				updaterLog("0x%08x (%d) : %llu\n >= (%u + 2)",
				           SCE_UPDATER_ERR_MEMFS_NOSPACE, 1679, m_nextFreeCluster, m_clusterCount);
				nextClus = 0u;
			} else {
				nextClus = allocateCluster(&nextErr);
			}
			writeFatEntry(curClus, nextClus);
			curClus = nextClus;
			fileSize -= copyLen;
			src += copyLen;
		}
	}
	return 0;
}

/* 0x8100f9ec */
int MemoryFileSystem::addFileFromStorage(const char *name, const char *srcPath, const MemFsStat *st)
{
	int lfnLen = 0;
	int needLfn;
	int allocErr = 0;
	SceUInt32 firstClus;
	SceUInt32 fileSize;
	SceUInt32 totalClus;
	SceUID fd;
	SceUInt32 curClus;
	SceUInt32 idx;
	int ret;

	needLfn = buildShortAndLongName(name, &lfnLen);
	if (needLfn < 0)
		return needLfn;

	if (m_nextFreeCluster >= (SceUInt64)(m_clusterCount + 2u)) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %llu\n >= (%u + 2)",
		           SCE_UPDATER_ERR_MEMFS_NOSPACE, 1679, m_nextFreeCluster, m_clusterCount);
		return SCE_UPDATER_ERR_MEMFS_NOSPACE;
	}

	firstClus = allocateCluster(&allocErr);
	if (allocErr != 0)
		return allocErr;

	ret = writeDirEntries(name, st, needLfn, lfnLen, m_serialNumber, firstClus);
	if (ret != 0)
		return ret;

	fileSize = (SceUInt32)st->size;
	if (fileSize == 0u)
		return 0;

	totalClus = (fileSize + m_clusterSize - 1u) / m_clusterSize;
	fd = sceIoOpen(srcPath, SCE_O_RDONLY, 0);
	if (fd < 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %s %o : %x\n", SCE_UPDATER_ERR_OPEN_FILE, 835, srcPath, 0, fd);
		return fd;
	}

	curClus = firstClus;
	for (idx = 0; idx < totalClus; idx++) {
		SceSSize nread = sceIoRead(fd, m_clusterBuf, m_clusterSize);
		SceUInt32 byteOff;
		SceUInt32 endPos;

		if (nread < 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x %u : %x\n",
			           SCE_UPDATER_ERR_READ_FILE, 850, fd, m_clusterSize, (int)nread);
			return (int)nread;
		}

		byteOff = clusterToByteOffset(curClus);
		if (m_imageCapacity < byteOff || m_imageCapacity < byteOff + (SceUInt32)nread) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %u\n", SCE_UPDATER_ERR_MEMFS_BOUNDS, 870, byteOff);
			return SCE_UPDATER_ERR_MEMFS_BOUNDS;
		}
		if (byteOff == 0u) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %u\n", SCE_UPDATER_ERR_MEMFS_BOUNDS, 874, 0u);
			return SCE_UPDATER_ERR_MEMFS_BOUNDS;
		}

		sceClibMemcpy(m_imageBase + byteOff, m_clusterBuf, (SceSize)nread);
		endPos = byteOff + m_clusterSize;
		if ((endPos % m_clusterSize) != 0u)
			m_usedImageSize = (SceUInt64)((endPos / m_clusterSize) + 1u) * (SceUInt64)m_clusterSize;
		else
			m_usedImageSize = (SceUInt64)endPos;

		if (idx + 1u == totalClus)
			break;

		{
			int nextErr = 0;
			SceUInt32 nextClus;
			if (m_nextFreeCluster >= (SceUInt64)(m_clusterCount + 2u)) {
				updaterLog("ERROR : ");
				updaterLog("0x%08x (%d) : %llu\n >= (%u + 2)",
				           SCE_UPDATER_ERR_MEMFS_NOSPACE, 1679, m_nextFreeCluster, m_clusterCount);
				nextClus = 0u;
			} else {
				nextClus = allocateCluster(&nextErr);
			}
			writeFatEntry(curClus, nextClus);
			curClus = nextClus;
		}
	}

	{
		int closeRet = sceIoClose(fd);
		if (closeRet < 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x : %x\n", SCE_UPDATER_ERR_CLOSE_FILE, 907, fd, closeRet);
		}
	}
	return 0;
}

/* 0x8100fd60 */
int MemoryFileSystem::createDirectory(const char *name, const MemFsStat *st, SceUInt32 *outCluster)
{
	int lfnLen = 0;
	int needLfn;
	int allocErr = 0;
	SceUInt32 dirClus;
	SceUInt32 parentClus;
	SceUInt32 byteOff;
	int ret;

	needLfn = buildShortAndLongName(name, &lfnLen);
	if (needLfn < 0)
		return needLfn;

	if (m_nextFreeCluster >= (SceUInt64)(m_clusterCount + 2u)) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %llu\n >= (%u + 2)",
		           SCE_UPDATER_ERR_MEMFS_NOSPACE, 1679, m_nextFreeCluster, m_clusterCount);
		return SCE_UPDATER_ERR_MEMFS_NOSPACE;
	}

	dirClus = allocateCluster(&allocErr);
	if (allocErr != 0)
		return allocErr;

	/* Build "." and ".." entries */
	sceClibMemset(m_sectorBuf, 0, sizeof(m_sectorBuf));
	sceClibMemset(m_sectorBuf, ' ', 11u);
	m_sectorBuf[0] = '.';
	m_sectorBuf[11] = 0x10u;
	m_sectorBuf[14] = (SceUInt8)(m_serialNumber & 0xFFu);
	m_sectorBuf[15] = (SceUInt8)((m_serialNumber >> 8) & 0xFFu);
	m_sectorBuf[16] = (SceUInt8)((m_serialNumber >> 16) & 0xFFu);
	m_sectorBuf[17] = (SceUInt8)((m_serialNumber >> 24) & 0xFFu);
	m_sectorBuf[20] = (SceUInt8)((dirClus >> 16) & 0xFFu);
	m_sectorBuf[21] = (SceUInt8)((dirClus >> 24) & 0xFFu);
	m_sectorBuf[22] = (SceUInt8)(m_serialNumber & 0xFFu);
	m_sectorBuf[23] = (SceUInt8)((m_serialNumber >> 8) & 0xFFu);
	m_sectorBuf[24] = (SceUInt8)((m_serialNumber >> 16) & 0xFFu);
	m_sectorBuf[25] = (SceUInt8)((m_serialNumber >> 24) & 0xFFu);
	m_sectorBuf[26] = (SceUInt8)(dirClus & 0xFFu);
	m_sectorBuf[27] = (SceUInt8)((dirClus >> 8) & 0xFFu);

	sceClibMemcpy(&m_sectorBuf[32], m_sectorBuf, 32u);
	parentClus = (SceUInt32)m_dirHeadCluster;
	m_sectorBuf[33] = '.';
	m_sectorBuf[52] = (SceUInt8)((parentClus >> 16) & 0xFFu);
	m_sectorBuf[53] = (SceUInt8)((parentClus >> 24) & 0xFFu);
	m_sectorBuf[58] = (SceUInt8)(parentClus & 0xFFu);
	m_sectorBuf[59] = (SceUInt8)((parentClus >> 8) & 0xFFu);

	byteOff = clusterToByteOffset(dirClus);
	if (byteOff > m_imageCapacity || m_imageCapacity < byteOff + 64u) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %u\n", SCE_UPDATER_ERR_MEMFS_BOUNDS, 761, byteOff);
		return SCE_UPDATER_ERR_MEMFS_BOUNDS;
	}
	if (byteOff == 0u) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %u\n", SCE_UPDATER_ERR_MEMFS_BOUNDS, 765, 0u);
		return SCE_UPDATER_ERR_MEMFS_BOUNDS;
	}

	sceClibMemcpy(m_imageBase + byteOff, m_sectorBuf, 64u);
	ret = writeDirEntries(name, st, needLfn, lfnLen, m_serialNumber, dirClus);
	if (ret == 0)
		*outCluster = dirClus;
	return ret;
}

/* 0x8100ff8c */
void MemoryFileSystem::setDirState(SceUInt64 entryCount, SceUInt64 curCluster, SceUInt64 dirHeadCluster)
{
	m_dirEntryCount = entryCount;
	m_curDirCluster = curCluster;
	m_dirHeadCluster = dirHeadCluster;
}

/* 0x8100ffb4 */
void MemoryFileSystem::getDirState(SceUInt64 *outEntryCount, SceUInt64 *outCurCluster,
                                   SceUInt64 *outDirHeadCluster)
{
	*outEntryCount = m_dirEntryCount;
	*outCurCluster = m_curDirCluster;
	*outDirHeadCluster = m_dirHeadCluster;
}
