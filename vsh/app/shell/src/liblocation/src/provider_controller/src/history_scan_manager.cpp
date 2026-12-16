/*
 * history_scan_manager.cpp: HistoryScanFileManager and HistoryScanManager implementation.
 */
#include "history_scan_manager.h"
#include "provider_internal.h"

#include <std/string.h>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_common.h>
#include <kernel/error.h>

static HistoryScanManager s_historyScanManager;

inline HistoryScanFileManager::HistoryScanFileManager()
	: m_fd(-1),
	  m_openCount(0),
	  m_indexNum(0),
	  m_headIndex(-1),
	  m_tailIndex(-1),
	  m_emptySize(0),
	  m_totalDataSize(0),
	  m_dirty(0),
	  m_fileSize(0)
{
	LocationLogger *logger = g_locationLogger;
	int ret = sceKernelCreateLwMutex(&m_mutex, "SceLocation_HSFM",
	    SCE_KERNEL_LW_MUTEX_ATTR_RECURSIVE, 0, NULL);
	if (ret != 0 && logger != NULL) {
		logger->Log(2, "[HistoryScan][FM] sceKernelCreateLwMutex error:0x%x line %d\n",
		    ret, 744);
	}
}

inline HistoryScanFileManager::~HistoryScanFileManager()
{
	LocationLogger *logger = g_locationLogger;
	CloseFile();
	int ret = sceKernelDeleteLwMutex(&m_mutex);
	if (ret != 0 && logger != NULL) {
		logger->Log(2, "[HistoryScan][FM] sceKernelDeleteLwMutex error:0x%x line %d\n",
		    ret, 757);
	}
}

int HistoryScanFileManager::WriteHeader(const HistoryScanFileHeader *header)
{
	LocationLogger *logger = g_locationLogger;
	int ret = 0;

	if (logger != NULL) {
		logger->Log(2, "HistoryScanFileManager::WriteHeader()\n");
	}

	SceOff seekRet = sceIoLseek(m_fd, 0, SCE_SEEK_SET);
	if (seekRet < 0) {
		if (logger != NULL) {
			logger->Log(2, "[HistoryScan][FM] sceIoLseek failed 0x%llx. \n", seekRet);
		}
		ret = (int)seekRet;
	} else {
		SceUInt32 buf[8];

		buf[0] = header->id;
		if (logger != NULL) {
			logger->Log(2, "header.id[0x%x]\n", buf[0]);
		}
		buf[1] = header->version;
		if (logger != NULL) {
			logger->Log(2, "header.version[%d]\n", buf[1]);
		}
		buf[2] = (SceUInt32)header->indexNum;
		if (logger != NULL) {
			logger->Log(2, "header.indexNum[%d]\n", buf[2]);
		}
		buf[3] = (SceUInt32)header->headIndex;
		if (logger != NULL) {
			logger->Log(2, "header.headIndex[%d]\n", buf[3]);
		}
		buf[4] = (SceUInt32)header->tailIndex;
		if (logger != NULL) {
			logger->Log(2, "header.tailIndex[%d]\n", buf[4]);
		}
		buf[5] = header->emptySize;
		if (logger != NULL) {
			logger->Log(2, "header.emptySize[%d]\n", buf[5]);
		}
		buf[6] = header->totalDataSize;
		if (logger != NULL) {
			logger->Log(2, "header.totalDataSize[%d]\n", buf[6]);
		}

		buf[7] = locationCalcChecksum(buf, 28, 0);
		if (logger != NULL) {
			logger->Log(2, "checkSum[%u]\n", buf[7]);
		}

		SceSSize wr = sceIoWrite(m_fd, buf, HISTORY_SCAN_HEADER_SIZE);
		if (wr < 0) {
			ret = wr;
		}
	}

	return ret;
}

int HistoryScanFileManager::InitFile(const HistoryScanFileHeader *header)
{
	LocationLogger *logger = g_locationLogger;
	int wr = 0;

	if (logger != NULL) {
		logger->Log(2, "[HistoryScan][FM] InitFile start. \n");
	}

	int ret = WriteHeader(header);
	if (ret == 0) {
		unsigned char zeroEntry[HISTORY_SCAN_INDEX_SIZE];

		m_fileSize += HISTORY_SCAN_HEADER_SIZE;
		sce_paf_memset(zeroEntry, 0, sizeof(zeroEntry));

		for (unsigned int i = 0; wr >= 0 && i < (unsigned int)header->indexNum; ++i) {
			wr = sceIoWrite(m_fd, zeroEntry, sizeof(zeroEntry));
			if (wr < 0) {
				ret = wr;
			} else {
				m_fileSize += wr;
			}
		}

		int syncRet = sceIoSyncByFd(m_fd, 0);
		if (syncRet < 0) {
			if (logger != NULL) {
				logger->Log(2, "[HistoryScan][FM] sceIoSyncByFd failed 0x%x. \n",
				    syncRet);
			}
			ret = syncRet;
		}

		if (ret == 0) {
			m_dirty = 0;
		}
		if (logger != NULL) {
			logger->Log(2, "[HistoryScan][FM] InitFile success. \n");
		}
	}

	return ret;
}

int HistoryScanFileManager::_CreateFile(const char *path, int flags, SceMode mode)
{
	LocationLogger *logger = g_locationLogger;
	if (logger != NULL) {
		logger->Log(2, "HistoryScanFileManager::_CreateFile(%s, %d, %d)\n",
		    path, flags, mode);
	}

	int ret = 0;
	if (m_fd >= 0) {
		if (logger != NULL) {
			logger->Log(2, "[HistoryScan][FM] _CreateFile already open. \n");
		}
		return 2;
	}

	char dirPath[128];
	const char *cursor = path;
	for (;;) {
		const char *sep = sce_paf_strchr(cursor, '\\');
		if (sep == NULL) {
			break;
		}
		int len = (int)(sep - path);
		if (len >= 127) {
			if (logger != NULL) {
				logger->Log(2, "[HistoryScan][FM] _CreateFile mkdir[%s] dirPathSize[%d]\n ",
				    dirPath, len);
			}
			return 1;
		}
		sce_paf_memcpy(dirPath, path, (SceSize)len);
		dirPath[len] = '\0';
		if (logger != NULL) {
			logger->Log(2, "[HistoryScan][FM] _CreateFile mkdir[%s] dirPathSize[%d]\n ",
			    dirPath, len);
		}
		sceIoMkdir(dirPath, 6);
		cursor = sep + 1;
	}

	m_fileSize = 0;
	m_fd = sceIoOpen(path, flags, mode);
	if (m_fd < 0) {
		if (logger != NULL) {
			logger->Log(2, "[HistoryScan][FM] sceIoOpen error:0x%x\n", m_fd);
		}
		ret = m_fd;
	}
	if (logger != NULL) {
		logger->Log(2, "[HistoryScan][FM] _CreateFile success. [%s] \n", path);
	}
	return ret;
}

int HistoryScanFileManager::ReadHeader(HistoryScanFileHeader *outHeader)
{
	LocationLogger *logger = g_locationLogger;

	SceOff seekRet = sceIoLseek(m_fd, 0, SCE_SEEK_SET);
	if (seekRet < 0) {
		if (logger != NULL) {
			logger->Log(2, "[HistoryScan][FM] sceIoLseek failed 0x%llx. \n", seekRet);
		}
		return (int)seekRet;
	}

	SceUInt32 buf[8];
	SceSSize rd = sceIoRead(m_fd, buf, HISTORY_SCAN_HEADER_SIZE);
	if (rd != HISTORY_SCAN_HEADER_SIZE) {
		if (logger != NULL) {
			logger->Log(2, "[HistoryScan][FM] sceIoRead failed 0x%x. \n", rd);
		}
		return (rd < 0) ? rd : 7;
	}

	SceUInt32 sum = locationCalcChecksum(buf, 28, 0);
	if (sum != buf[7]) {
		if (logger != NULL) {
			logger->Log(2, "Check sum error(%u, %u)\n", sum, buf[7]);
		}
		return 3;
	}

	outHeader->id = buf[0];
	if (logger != NULL) {
		logger->Log(2, "header.id[0x%x]\n", outHeader->id);
	}
	outHeader->version = buf[1];
	if (logger != NULL) {
		logger->Log(2, "header.version[0x%x]\n", outHeader->version);
	}
	outHeader->indexNum = (int)buf[2];
	if (logger != NULL) {
		logger->Log(2, "header.indexNum[%d]\n", outHeader->indexNum);
	}
	outHeader->headIndex = (int)buf[3];
	if (logger != NULL) {
		logger->Log(2, "header.headIndex[%d]\n", outHeader->headIndex);
	}
	outHeader->tailIndex = (int)buf[4];
	if (logger != NULL) {
		logger->Log(2, "header.tailIndex[%d]\n", outHeader->tailIndex);
	}
	outHeader->emptySize = buf[5];
	if (logger != NULL) {
		logger->Log(2, "header.emptySize[%d]\n", outHeader->emptySize);
	}
	outHeader->totalDataSize = buf[6];
	if (logger != NULL) {
		logger->Log(2, "header.totalDataSize[%d]\n", outHeader->totalDataSize);
	}

	return 0;
}

int HistoryScanFileManager::_OpenFile(const char *path, int flags, SceMode mode)
{
	LocationLogger *logger = g_locationLogger;

	if (m_fd >= 0) {
		if (logger != NULL) {
			logger->Log(2, "[HistoryScan][FM] _OpenFile already open. \n");
		}
		return 2;
	}

	m_fd = sceIoOpen(path, flags, mode);
	if (m_fd < 0) {
		if (logger != NULL) {
			logger->Log(2, "[HistoryScan][FM] sceIoOpen error:0x%x\n", m_fd);
		}
		m_fileSize = 0;
	} else {
		VfsBuffCtlIoctlArg ioctlParam;
		sce_paf_memset(&ioctlParam, 0, sizeof(ioctlParam));
		ioctlParam.ioCacheSize = 4096;
		ioctlParam.mask = 8;
		sceIoIoctl(m_fd, 0x1001, &ioctlParam, sizeof(ioctlParam), NULL, 0);

		SceIoStat st = { 0 };
		sceIoGetstatByFd(m_fd, &st);
		m_fileSize = (int)st.st_size;
	}

	if (logger != NULL) {
		logger->Log(2, "[HistoryScan][FM] _OpenFile fd[%d]\n", m_fd);
	}
	return (m_fd < 0) ? m_fd : 0;
}

inline int HistoryScanFileManager::_CloseFile()
{
	LocationLogger *logger = g_locationLogger;
	int ret = 0;

	if (m_fd < 0) {
		if (logger != NULL) {
			logger->Log(2, "[HistoryScan][FM] sceIoClose don't open file. \n");
		}
	} else {
		ret = sceIoClose(m_fd);
		if (logger != NULL) {
			logger->Log(2, "[HistoryScan][FM] sceIoClose result[0x%x]. \n", ret);
		}
		if (ret == 0) {
			m_fd = -1;
			m_dirty = 0;
			m_fileSize = 0;
			m_indexNum = 0;
			m_headIndex = -1;
			m_tailIndex = -1;
			m_emptySize = 0;
			m_totalDataSize = 0;
		}
	}
	return ret;
}

inline int HistoryScanFileManager::WriteFlush()
{
	LocationLogger *logger = g_locationLogger;
	int ret = 0;

	if (m_dirty != 0) {
		ret = sceIoSyncByFd(m_fd, 0);
		if (ret >= 0) {
			m_dirty = 0;
			if (logger != NULL) {
				logger->Log(2, "[HistoryScan][FM] WriteFlush success. \n");
			}
			ret = 0;
		} else {
			if (logger != NULL) {
				logger->Log(2, "[HistoryScan][FM] sceIoSyncByFd failed 0x%x. \n", ret);
			}
		}
	}
	return ret;
}

int HistoryScanFileManager::OpenFile(const char *path)
{
	LocationLogger *logger = g_locationLogger;
	int ret = sceKernelLockLwMutex(&m_mutex, 1, NULL);
	if (ret != 0) {
		return ret;
	}

	if (m_openCount > 0) {
		if (logger != NULL) {
			logger->Log(2, "[HistoryScan][FM] file is open already\n");
		}
		ret = 0;
	} else {
		HistoryScanFileHeader header;

		if (_OpenFile(path, SCE_O_RDWR | 0x10000, 6) == 0) {
			ret = ReadHeader(&header);
			if (ret == 0) {
				if (header.id != HISTORY_SCAN_FILE_MAGIC) {
					if (logger != NULL) {
						logger->Log(2, "[HistoryScan][FM] file broken?? %d. [%x] \n",
						    795, header.id);
					}
					ret = 3;
				} else if (header.version != HISTORY_SCAN_FILE_VERSION) {
					if (logger != NULL) {
						logger->Log(2, "[HistoryScan][FM] file version different. %d [%d]. \n",
						    800, header.version);
					}
					ret = 4;
				}
			}
			if (ret != 0) {
				_CloseFile();
			}
		} else {
			if (logger != NULL) {
				logger->Log(2, "[HistoryScan][FM] Creating new file \n");
			}
			header.id = HISTORY_SCAN_FILE_MAGIC;
			header.version = HISTORY_SCAN_FILE_VERSION;
			header.indexNum = HISTORY_SCAN_INDEX_NUM;
			header.headIndex = -1;
			header.tailIndex = -1;
			header.emptySize = HISTORY_SCAN_TOTAL_DATA_SIZE;
			header.totalDataSize = HISTORY_SCAN_TOTAL_DATA_SIZE;

			ret = sceKernelLockLwMutex(&m_mutex, 1, NULL);
			if (ret == 0) {
				ret = _CreateFile(path, SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC | 0x10000, 6);
				if (ret == 0) {
					ret = InitFile(&header);
				}
				int unlockRet = sceKernelUnlockLwMutex(&m_mutex, 1);
				if (unlockRet != 0) {
					ret = unlockRet;
				}
			}
		}

		if (ret == 0) {
			m_indexNum = header.indexNum;
			m_headIndex = header.headIndex;
			m_tailIndex = header.tailIndex;
			m_emptySize = header.emptySize;
			m_totalDataSize = header.totalDataSize;
		}
	}

	if (ret == 0) {
		++m_openCount;
	}

	int unlockRet = sceKernelUnlockLwMutex(&m_mutex, 1);
	if (unlockRet != 0) {
		ret = unlockRet;
	}
	return ret;
}

int HistoryScanFileManager::CloseFile()
{
	LocationLogger *logger = g_locationLogger;
	int ret = sceKernelLockLwMutex(&m_mutex, 1, NULL);
	if (ret != 0) {
		return ret;
	}

	if (m_fd < 0) {
		ret = 1;
	} else {
		WriteFlush();
		--m_openCount;
		if (m_openCount != 0) {
			if (logger != NULL) {
				logger->Log(2, "[HistoryScan][FM] history file is still open\n");
			}
			ret = 0;
		} else {
			if (logger != NULL) {
				logger->Log(2, "[HistoryScan][FM] closing history file\n");
			}
			ret = _CloseFile();
		}
	}

	int unlockRet = sceKernelUnlockLwMutex(&m_mutex, 1);
	if (unlockRet != 0) {
		ret = unlockRet;
	}
	return ret;
}

int HistoryScanFileManager::WriteTableDataToHead(const SceRtcTick *timestamp,
    unsigned int offset, const void *data, unsigned int size)
{
	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		logger->Log(2, "WriteTableDataToHead(timestamp[%lld], size[%d] m_headIndex[%d])\n",
		    timestamp->tick, size, m_headIndex);
	}

	int nextIndex = (m_headIndex + 1) % m_indexNum;
	int seekRet = sceIoLseek32(m_fd, HISTORY_SCAN_INDEX_SIZE * nextIndex + HISTORY_SCAN_HEADER_SIZE,
	    SCE_SEEK_SET);
	if (seekRet < 0) {
		return seekRet;
	}

	SceRtcTick ts = *timestamp;
	SceUInt32 sum = locationCalcChecksum(data, size, 0);
	int ret = 0;

	if (g_locationLogger != NULL) {
		g_locationLogger->Log(2, "WriteTableData:timestamp[%lld] offset[%u] size[%u] sum[%u]\n",
		    ts.tick, offset, size, sum);
	}

	HistoryScanIndexEntry entry;
	entry.timestamp = ts;
	entry.offset = offset;
	entry.size = size;
	entry.checksum = sum;

	SceSSize wr = sceIoWrite(m_fd, &entry, sizeof(entry));
	if (wr < 0) {
		ret = wr;
	}
	if (ret < 0) {
		return ret;
	}

	m_headIndex = nextIndex;
	if (m_tailIndex < 0 || nextIndex == m_tailIndex) {
		++m_tailIndex;
	}
	m_dirty = 1;

	if (logger != NULL) {
		logger->Log(2, "[HistoryScan][FM]  timestamp[%lld] Offset[0x%x] Index[%d] result[%d]\n",
		    ts.tick, offset, nextIndex, ret);
	}
	return 0;
}

int HistoryScanFileManager::ReadTableData(HistoryScanIndexEntry *outEntry)
{
	LocationLogger *logger = g_locationLogger;
	int ret = 0;
	HistoryScanIndexEntry entry;

	SceSSize rd = sceIoRead(m_fd, &entry, sizeof(entry));
	if (rd != (SceSSize)sizeof(entry)) {
		ret = (rd < 0) ? rd : 7;
	}

	if (ret == 0) {
		*outEntry = entry;
		if (logger != NULL) {
			logger->Log(2, "timestamp(key)[%lld] offset[%u] size[%d] sum[%u]\n",
			    entry.timestamp.tick, entry.offset, entry.size, entry.checksum);
		}
	}
	return ret;
}

int HistoryScanFileManager::WriteScanInfo(const void *data, SceSize size, unsigned int *outOffset)
{
	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		logger->Log(2, "HistoryScanFileManager::WriteScanInfo(%d)\n", size);
	}

	unsigned int dataStart = (unsigned int)(HISTORY_SCAN_INDEX_SIZE * m_indexNum + HISTORY_SCAN_HEADER_SIZE);
	unsigned int maxFileSize = dataStart + m_totalDataSize;
	unsigned int writeOffset = dataStart;
	int ret = 0;

	if (m_headIndex >= 0) {
		ret = sceIoLseek32(m_fd, HISTORY_SCAN_INDEX_SIZE * m_headIndex + HISTORY_SCAN_HEADER_SIZE,
		    SCE_SEEK_SET);
		if (ret >= 0) {
			HistoryScanIndexEntry headEntry;
			ret = ReadTableData(&headEntry);
			writeOffset = headEntry.offset + headEntry.size;
			if (writeOffset >= maxFileSize) {
				writeOffset -= m_totalDataSize;
			}
		}
	}

	if (ret >= 0) {
		*outOffset = writeOffset;
		if (logger != NULL) {
			logger->Log(2, "writeOffset[%u] + buffSize[%u] = %u : max_file_size[%u]\n",
			    writeOffset, size, writeOffset + size, maxFileSize);
		}

		int wr;
		if (writeOffset + size <= maxFileSize) {
			if (logger != NULL) {
				logger->Log(2, "can write data at a time\n");
			}
			wr = sceIoPwrite(m_fd, data, size, (SceOff)writeOffset);
		} else {
			unsigned int firstPart = maxFileSize - writeOffset;
			if (logger != NULL) {
				logger->Log(2, "writing 1st %d bytes to %u\n", firstPart, writeOffset);
			}
			wr = sceIoPwrite(m_fd, data, firstPart, (SceOff)writeOffset);
			if (wr >= 0) {
				unsigned int wrapOffset = (unsigned int)(HISTORY_SCAN_INDEX_SIZE * m_indexNum + HISTORY_SCAN_HEADER_SIZE);
				unsigned int remain = size - firstPart;
				if (logger != NULL) {
					logger->Log(2, "writing remaining %d bytes to %u\n", remain, wrapOffset);
				}
				wr = sceIoPwrite(m_fd, (const unsigned char *)data + firstPart, remain, (SceOff)wrapOffset);
			}
		}

		if (wr >= 0) {
			SceIoStat st = { 0 };
			sceIoGetstatByFd(m_fd, &st);
			m_fileSize = (int)st.st_size;
			if (logger != NULL) {
				logger->Log(2, "file size is now %d\n", m_fileSize);
			}
			m_emptySize -= size;
			if (logger != NULL) {
				logger->Log(2, "m_emptySize is now %d\n", m_emptySize);
			}
			ret = 0;
			m_dirty = 1;
		}
	}

	if (logger != NULL) {
		logger->Log(2, "HistoryScanFileManager::WriteScanInfo() returns 0x%x\n", ret);
	}
	return ret;
}

int HistoryScanFileManager::RemoveOldScanInfo(unsigned int requiredSize)
{
	LocationLogger *logger = g_locationLogger;
	int tailIdx = m_tailIndex;
	unsigned int freeSpace = m_emptySize;

	if (logger != NULL) {
		logger->Log(2, "RemoveOldScanInfo(%u) m_emptySize[%u]\n", requiredSize, freeSpace);
	}

	int ret = sceIoLseek32(m_fd, HISTORY_SCAN_INDEX_SIZE * m_tailIndex + HISTORY_SCAN_HEADER_SIZE,
	    SCE_SEEK_SET);
	if (ret < 0) {
		return ret;
	}

	while (freeSpace < requiredSize && ret >= 0) {
		HistoryScanIndexEntry entry;
		ret = ReadTableData(&entry);
		if (ret < 0) {
			continue;
		}
		freeSpace += entry.size;
		if (logger != NULL) {
			logger->Log(2, "current_free_space is now %u\n", freeSpace);
		}
		if (tailIdx == m_indexNum - 1) {
			tailIdx = 0;
			ret = sceIoLseek32(m_fd, HISTORY_SCAN_HEADER_SIZE, SCE_SEEK_SET);
		} else {
			++tailIdx;
		}
	}

	if (ret >= 0) {
		m_tailIndex = tailIdx;
		m_emptySize = freeSpace;
		m_dirty = 1;
		ret = 0;
	}
	return ret;
}

int HistoryScanFileManager::SaveScanInfo(SceRtcTick timestamp, const void *data, unsigned int size)
{
	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		logger->Log(2, "[HistoryScan][FM] SaveScanInfo(%lld, buffSize=%u) start ======== \n",
		    timestamp.tick, size);
	}

	if (size > m_totalDataSize) {
		return 8;
	}

	int ret = sceKernelLockLwMutex(&m_mutex, 1, NULL);
	if (ret != 0) {
		return ret;
	}

	ret = RemoveOldScanInfo(size);
	if (ret != 0) {
		return ret;
	}

	unsigned int writeOffset;
	ret = WriteScanInfo(data, size, &writeOffset);
	if (ret == 0) {
		ret = WriteTableDataToHead(&timestamp, writeOffset, data, size);
		if (ret == 0) {
			HistoryScanFileHeader header;
			header.id = HISTORY_SCAN_FILE_MAGIC;
			header.version = HISTORY_SCAN_FILE_VERSION;
			header.indexNum = HISTORY_SCAN_INDEX_NUM;
			header.headIndex = m_headIndex;
			header.tailIndex = m_tailIndex;
			header.emptySize = m_emptySize;
			header.totalDataSize = m_totalDataSize;
			ret = WriteHeader(&header);
		}
	}

	if (logger != NULL) {
		logger->Log(2, "[HistoryScan][FM] SaveScanInfo success. save timestamp[%lld] [%llx]\n",
		    timestamp.tick, timestamp.tick);
	}

	int flushRet = WriteFlush();
	if (flushRet < 0) {
		ret = flushRet;
	}

	int unlockRet = sceKernelUnlockLwMutex(&m_mutex, 1);
	if (unlockRet != 0) {
		ret = unlockRet;
	}
	return ret;
}

int HistoryScanFileManager::ReadScanInfo(unsigned int offset, void *buf, SceSize size,
    SceUInt32 expectedSum)
{
	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		logger->Log(2, "HistoryScanFileManager::ReadScanInfo(offset=%u, size=%u, sum=%u)\n",
		    offset, size, expectedSum);
	}

	if (buf == NULL) {
		if (logger != NULL) {
			logger->Log(2, "[HistoryScan][FM] internal error %d. \n", 1507);
		}
		return 1;
	}

	unsigned int maxFileSize = (unsigned int)(HISTORY_SCAN_INDEX_SIZE * m_indexNum + HISTORY_SCAN_HEADER_SIZE) +
	    m_totalDataSize;
	if (logger != NULL) {
		logger->Log(2, "offset[%u] + buffSize[%u] = %u : max_file_size[%u]\n",
		    offset, size, offset + size, maxFileSize);
	}

	unsigned int logOffset = offset;
	int rd;
	if (offset + size <= maxFileSize) {
		if (logger != NULL) {
			logger->Log(2, "can read data at a time\n");
		}
		rd = sceIoPread(m_fd, buf, size, (SceOff)offset);
	} else {
		unsigned int firstPart = maxFileSize - offset;
		if (logger != NULL) {
			logger->Log(2, "reading 1st %d bytes from %u\n", firstPart, offset);
		}
		rd = sceIoPread(m_fd, buf, firstPart, (SceOff)offset);
		if (rd >= 0) {
			unsigned int wrapOffset = (unsigned int)(HISTORY_SCAN_INDEX_SIZE * m_indexNum + HISTORY_SCAN_HEADER_SIZE);
			logOffset = wrapOffset;
			unsigned int remain = size - firstPart;
			if (logger != NULL) {
				logger->Log(2, "reading remaining %d bytes from %u\n", remain, logOffset);
			}
			rd += sceIoPread(m_fd, (unsigned char *)buf + firstPart, remain, (SceOff)wrapOffset);
		}
	}

	int ret = rd;
	if (rd < 0) {
		if (logger != NULL) {
			logger->Log(2, "[HistoryScan][FM] sceIoRead failed 0x%x. size[%d] offset[0x%x] \n",
			    rd, size, logOffset);
		}
	} else if ((SceSize)rd != size) {
		if (logger != NULL) {
			logger->Log(2, "[HistoryScan][FM] sceIoRead failed %d. size[%d] offset[0x%x] \n",
			    rd, size, logOffset);
		}
		ret = 7;
	} else {
		SceUInt32 sum = locationCalcChecksum(buf, size, 0);
		if (sum != expectedSum) {
			if (logger != NULL) {
				logger->Log(2, "Check sum error (%u, %u)\n", sum, expectedSum);
			}
			ret = 6;
		} else {
			ret = 0;
		}
	}

	if (logger != NULL) {
		logger->Log(2, "[HistoryScan][FM] ReadScanInfo returns 0x%x. dataOffset[0x%x]\n",
		    ret, logOffset);
	}
	return ret;
}

int HistoryScanFileManager::SearchTable(int searchMode, SceRtcTick searchKey,
    HistoryScanIndexEntry *outEntry)
{
	LocationLogger *logger = g_locationLogger;
	int skipCount = 0;
	(void)searchMode;

	if (logger != NULL) {
		logger->Log(2, "HistoryScanFileManager::SearchTable(%lld)\n", searchKey.tick);
	}

	if (m_headIndex < 0 || m_tailIndex < 0) {
		return 9;
	}

	int skipAt = m_headIndex + 1;
	int idx = m_tailIndex;
	int endIdx = m_headIndex;
	int seekPos;

	if (m_tailIndex > m_headIndex) {
		idx = 0;
		endIdx = m_indexNum - 1;
		skipCount = m_tailIndex - m_headIndex - 1;
		seekPos = HISTORY_SCAN_HEADER_SIZE;
	} else {
		seekPos = HISTORY_SCAN_INDEX_SIZE * idx + HISTORY_SCAN_HEADER_SIZE;
	}

	int ret = sceIoLseek32(m_fd, seekPos, SCE_SEEK_SET);
	if (ret < 0) {
		return ret;
	}

	int found = 0;
	do {
		if (idx > endIdx) {
			break;
		}
		if (ret < 0) {
			return ret;
		}
		if (idx == skipAt) {
			idx += skipCount;
			ret = sceIoLseek32(m_fd, HISTORY_SCAN_INDEX_SIZE * skipCount, SCE_SEEK_CUR);
		}
		if (ret >= 0) {
			ret = ReadTableData(outEntry);
			if (ret >= 0 && locationCompareTick(&searchKey, &outEntry->timestamp) != 0) {
				ret = 0;
				found = 1;
			}
		}
		++idx;
	} while (found == 0);

	if (ret >= 0 && found == 0) {
		ret = 9;
	}
	return ret;
}

int HistoryScanFileManager::AllocLoadScanInfo(const SceRtcTick *searchKey, SceRtcTick *outTimestamp,
    void **outData, SceSize *outSize)
{
	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		logger->Log(2, "AllocLoadScanInfo(searchKey[%lld])\n", searchKey->tick);
	}

	int ret = sceKernelLockLwMutex(&m_mutex, 1, NULL);
	if (ret == 0) {
		HistoryScanIndexEntry entry;
		ret = SearchTable(0, *searchKey, &entry);
		if (ret == 0) {
			unsigned char *buf = new unsigned char[entry.size];
			*outData = buf;
			if (buf != NULL) {
				ret = ReadScanInfo(entry.offset, buf, entry.size, entry.checksum);
				if (ret != 0) {
					if (logger != NULL) {
						logger->Log(2, "[HistoryScan][FM] ReadScanInfo failure 0x%x. \n",
						    ret);
					}
					delete[] (unsigned char *)(*outData);
					*outData = NULL;
				} else {
					*outTimestamp = entry.timestamp;
					*outSize = entry.size;
				}
			} else {
				ret = 1;
			}
		}

		int unlockRet = sceKernelUnlockLwMutex(&m_mutex, 1);
		if (unlockRet != 0) {
			ret = unlockRet;
		}
	}

	if (logger != NULL) {
		logger->Log(2, "[HistoryScan][FM] AllocLoadScanInfo returns 0x%x.\n", ret);
	}
	return ret;
}

inline int HistoryScanFileManager::RemoveFile(const char *path)
{
	LocationLogger *logger = g_locationLogger;
	int ret = sceKernelLockLwMutex(&m_mutex, 1, NULL);
	if (ret == 0) {
		ret = sceIoRemove(path);
		if (ret != 0 && logger != NULL) {
			logger->Log(2, "[HistoryScan][FM] sceIoRemove error. 0x%x. path[%s] \n",
			    ret, path);
		}
		int unlockRet = sceKernelUnlockLwMutex(&m_mutex, 1);
		if (unlockRet != 0) {
			ret = unlockRet;
		}
	}
	return ret;
}

inline int HistoryScanManager::CheckOperation(int modeMask)
{
	LocationLogger *logger = g_locationLogger;
	int ok = 0;

	int ret = sceKernelLockLwMutex(&m_sessionMutex, 1, NULL);
	if (ret != 0) {
		if (logger != NULL) {
			logger->Log(2, "[HistoryScan][Manager] sceKernelLockLwMutex error 0x%x. \n", ret);
		}
		return 0;
	}

	if ((m_mode & modeMask) != 0) {
		ok = 1;
	} else if (logger != NULL) {
		logger->Log(2, "[HistoryScan][Manager] CheckOperation m_mode[0x%x] mode[0x%x] \n",
		    m_mode, modeMask);
	}

	sceKernelUnlockLwMutex(&m_sessionMutex, 1);
	return ok;
}

int HistoryScanManager::Term()
{
	LocationLogger *logger = g_locationLogger;
	int ret = 0;

	if (m_dataMutexRes == 0) {
		ret = sceKernelDeleteLwMutex(&m_dataMutex);
		if (ret != 0 && logger != NULL) {
			logger->Log(2, "[HistoryScan][Manager] sceKernelDeleteLwMutex error:0x%x\n", ret);
		}
		m_dataMutexRes = -1;
	}

	if (m_sessionMutexRes == 0) {
		int delRet = sceKernelDeleteLwMutex(&m_sessionMutex);
		if (delRet != 0) {
			if (logger != NULL) {
				logger->Log(2, "[HistoryScan][Manager] sceKernelDeleteLwMutex error:0x%x\n",
				    ret);
			}
			ret = delRet;
		}
		m_sessionMutexRes = -1;
	}

	int closeRet = m_fileMgr.CloseFile();
	if (closeRet != 0) {
		if (logger != NULL) {
			logger->Log(2, "[HistoryScan][Manager] ~HistoryScanManager. CloseFile [%d]. \n",
			    ret);
		}
		ret = closeRet;
	}

	int close4gRet = m_fileForGame.Close();
	if (close4gRet != 0) {
		if (logger != NULL) {
			logger->Log(2, "[HistoryScan][Manager] ~HistoryScanManager. m_fileForGame.Close() result:0x%08x \n",
			    ret);
		}
		ret = close4gRet;
	}

	return ret;
}

int HistoryScanManager::Init()
{
	LocationLogger *logger = g_locationLogger;
	int ret = 0;

	m_mode = 1;
	m_sessionMutexRes = sceKernelCreateLwMutex(&m_sessionMutex, "SceLocation_HSM_Session",
	    SCE_KERNEL_LW_MUTEX_ATTR_RECURSIVE, 0, NULL);
	if (m_sessionMutexRes != 0) {
		if (logger != NULL) {
			logger->Log(2, "[HistoryScan][Manager] sceKernelCreateLwMutex error:0x%x line %d\n",
			    ret, 151);
		}
		m_mode = 0;
		ret = m_sessionMutexRes;
	}

	if (ret == 0) {
		m_dataMutexRes = sceKernelCreateLwMutex(&m_dataMutex, "SceLocation_HSM_data",
		    SCE_KERNEL_LW_MUTEX_ATTR_RECURSIVE, 0, NULL);
		if (m_dataMutexRes != 0) {
			if (logger != NULL) {
				logger->Log(2, "[HistoryScan][Manager] sceKernelCreateLwMutex error:0x%x line %d\n",
				    ret, 159);
			}
			m_mode = 0;
			ret = m_dataMutexRes;
		}
	}

	if (ret != 0) {
		Term();
	}
	return ret;
}

int HistoryScanManager::SetMode(int mode)
{
	LocationLogger *logger = g_locationLogger;

	if (!CheckOperation(3)) {
		return 5;
	}

	switch (mode) {
	case 1:
	case 2:
		break;
	default:
		return 3;
	}

	int ret = sceKernelLockLwMutex(&m_sessionMutex, 1, NULL);
	if (ret == 0) {
		if (mode == 1) {
			if (logger != NULL) {
				logger->Log(2, "[HistoryScan][Manager] SetMode. init mode. base[%d] \n", m_mode);
			}
			m_mode = mode;
			ret = 0;
		} else if (m_mode == mode) {
			if (logger != NULL) {
				logger->Log(2, "[HistoryScan][Manager] SetMode. no change in the mode. [0x%x]. \n",
				    mode);
			}
			ret = 0;
		} else if (mode == 2) {
			m_mode = mode;
			ret = 0;
		}

		int unlockRet = sceKernelUnlockLwMutex(&m_sessionMutex, 1);
		if (unlockRet != 0) {
			ret = unlockRet;
		}
	} else {
		if (logger != NULL) {
			logger->Log(2, "[HistoryScan][Manager] ModeMutexLock error:0x%x\n", ret);
		}
	}
	return ret;
}

int HistoryScanManager::SetToken(const void *data, SceSize size)
{
	int ret = 0;

	if (sceKernelLockLwMutex(&m_dataMutex, 1, NULL) == 0) {
		int status = 5;
		if (m_token.data != NULL) {
			delete[] m_token.data;
		}
		m_token.size = 0;

		if (data != NULL && size != 0) {
			m_token.data = new(g_locationHeap) unsigned char[size];
			if (m_token.data != NULL) {
				sce_paf_memcpy(m_token.data, data, size);
				m_token.size = (int)size;
				status = 0;
			}
		} else {
			m_token.data = NULL;
			status = 0;
		}

		ret = status;
		int unlockRet = sceKernelUnlockLwMutex(&m_dataMutex, 1);
		if (unlockRet != 0) {
			ret = unlockRet;
		}
	}
	return ret;
}

int HistoryScanManager::_saveHistoryForGame(const char *titleId, SceRtcTick timestamp)
{
	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		logger->Log(2, "HistoryScanManager::_saveHistoryForGame(%lld)\n", timestamp.tick);
	}

	if (!CheckOperation(2)) {
		return 5;
	}

	int ret = sceKernelLockLwMutex(&m_dataMutex, 1, NULL);
	if (ret == 0) {
		if (m_token.data != NULL) {
			int openRet = m_fileForGame.Open();
			if (openRet != 0) {
				if (logger != NULL) {
					logger->Log(2, "Removing history file.\n");
				}
				m_fileForGame.RemoveFile();
				if (logger != NULL) {
					logger->Log(2, "Creating new history file.\n");
				}
				openRet = m_fileForGame.FileCreate();
			}

			if (openRet != 0) {
				ret = 5;
			} else {
				if (logger != NULL) {
					logger->Log(2, "SaveHistory &token[0x%x], token_size[%d]\n",
					    m_token.data, m_token.size);
				}

				ret = m_fileForGame.SaveToken(titleId, &timestamp, &m_token);
				if (ret == 3 || ret == 4 || ret == 5 || ret == 6 ||
				    ret == 7 || ret == 8 || ret == 9 || ret == 10) {
					if (logger != NULL) {
						logger->Log(2, "Removing history file.\n");
					}
					m_fileForGame.RemoveFile();
					ret = 2;
				} else if (ret == 6) {
					ret = 6;
				} else if (ret != 0) {
					ret = 4;
				}

				int closeRet = m_fileForGame.Close();
				if (closeRet != 0) {
					ret = closeRet;
				}
			}
		} else {
			ret = 2;
		}

		int unlockRet = sceKernelUnlockLwMutex(&m_dataMutex, 1);
		if (unlockRet != 0) {
			ret = unlockRet;
		}
	}

	if (logger != NULL) {
		logger->Log(2, "HistoryScanManager::_saveHistoryForGame(%lld) returns 0x%x\n",
		    timestamp.tick, ret);
	}
	return ret;
}

int HistoryScanManager::OpenHistoryFile()
{
	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		logger->Log(2, "[HistoryScan][Manager] OpenHistoryFile.\n");
	}

	int ret = m_fileMgr.OpenFile(HISTORY_SCAN_FILE_PATH);
	if (ret == 3 || ret == SCE_ERROR_ERRNO_ENOENT || ret == 4) {
		if (ret == 3 || ret == 4) {
			if (logger != NULL) {
				logger->Log(2, "removing history file\n");
			}
			ret = m_fileMgr.RemoveFile(HISTORY_SCAN_FILE_PATH);
			if (ret != 0) {
				return ret;
			}
		}
		if (logger != NULL) {
			logger->Log(2, "Creating New History File\n");
		}
		ret = m_fileMgr.OpenFile(HISTORY_SCAN_FILE_PATH);
	}
	return ret;
}

int HistoryScanManager::_saveHistoryForNear(const char *titleId, SceRtcTick timestamp)
{
	LocationLogger *logger = g_locationLogger;
	(void)titleId;

	if (logger != NULL) {
		logger->Log(2, "HistoryScanManager::_saveHistoryForNear(%lld)\n", timestamp.tick);
	}

	if (!CheckOperation(2)) {
		return 5;
	}

	int ret = sceKernelLockLwMutex(&m_dataMutex, 1, NULL);
	if (ret == 0) {
		if (m_token.data != NULL) {
			ret = OpenHistoryFile();
			if (ret == 0) {
				if (logger != NULL) {
					logger->Log(2, "SaveHistory &token[0x%x], token_size[%d]\n",
					    m_token.data, m_token.size);
				}
				ret = m_fileMgr.SaveScanInfo(timestamp, m_token.data, (unsigned int)m_token.size);
				if (ret > 0) {
					ret = 4;
				}
				int closeRet = m_fileMgr.CloseFile();
				if (closeRet != 0) {
					ret = closeRet;
				}
			}
		} else {
			ret = 2;
		}

		int unlockRet = sceKernelUnlockLwMutex(&m_dataMutex, 1);
		if (unlockRet != 0) {
			ret = unlockRet;
		}
	}

	if (logger != NULL) {
		logger->Log(2, "HistoryScanManager::_saveHistoryForNear(%lld) returns 0x%x\n",
		    timestamp.tick, ret);
	}
	return ret;
}

int HistoryScanManager::SaveHistory(const char *titleId, SceRtcTick timestamp, unsigned char mode)
{
	if (mode == 1) {
		return _saveHistoryForNear(titleId, timestamp);
	}
	return _saveHistoryForGame(titleId, timestamp);
}

int HistoryScanManager::_loadHistoryDataForGame(const char *titleId, const SceRtcTick *timestamp,
    History4gToken *outToken)
{
	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		logger->Log(2, "HistoryScanManager::_loadHistoryDataForGame(%lld) \n", timestamp->tick);
	}

	int ret = sceKernelLockLwMutex(&m_dataMutex, 1, NULL);
	if (ret == 0) {
		if (m_fileForGame.Open() != 0) {
			if (logger != NULL) {
				logger->Log(2, "Removing history file.\n");
			}
			m_fileForGame.RemoveFile();
			ret = 1;
		} else {
			ret = m_fileForGame.LoadToken(titleId, timestamp, outToken);
			if (ret == 3 || ret == 4 || ret == 5 || ret == 6 ||
			    ret == 7 || ret == 8 || ret == 9 || ret == 10) {
				if (logger != NULL) {
					logger->Log(2, "Removing history file.\n");
				}
				m_fileForGame.RemoveFile();
				ret = 1;
			} else if (ret == 1) {
				ret = 1;
			} else if (ret == 2) {
				ret = 6;
			} else if (ret != 0) {
				ret = 4;
			}

			int closeRet = m_fileForGame.Close();
			if (closeRet != 0) {
				ret = closeRet;
			}
		}

		int unlockRet = sceKernelUnlockLwMutex(&m_dataMutex, 1);
		if (unlockRet != 0) {
			ret = unlockRet;
		}
	}

	if (logger != NULL) {
		logger->Log(2, "HistoryScanManager::_loadHistoryDataForGame(%lld) returns 0x%x\n",
		    timestamp->tick, ret);
	}
	return ret;
}

int HistoryScanManager::_loadHistoryDataForNear(const SceRtcTick *timestamp,
    History4gToken *outToken)
{
	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		logger->Log(2, "HistoryScanManager::_loadHistoryDataForNear(%lld) \n", timestamp->tick);
	}

	int ret = sceKernelLockLwMutex(&m_dataMutex, 1, NULL);
	if (ret == 0) {
		ret = OpenHistoryFile();
		if (ret == 0) {
			SceRtcTick loadedTick;
			ret = m_fileMgr.AllocLoadScanInfo(timestamp, &loadedTick,
			    (void **)&outToken->data, (SceSize *)&outToken->size);
			if (ret == 9 || ret == 6) {
				ret = 1;
			} else if (ret != 0) {
				ret = 4;
			}

			int closeRet = m_fileMgr.CloseFile();
			if (closeRet != 0) {
				ret = closeRet;
			}
		}

		int unlockRet = sceKernelUnlockLwMutex(&m_dataMutex, 1);
		if (unlockRet != 0) {
			ret = unlockRet;
		}
	}

	if (logger != NULL) {
		logger->Log(2, "HistoryScanManager::_loadHistoryDataForNear(%lld) returns 0x%x\n",
		    timestamp->tick, ret);
	}
	return ret;
}

int HistoryScanManager::LoadHistoryData(const char *titleId, const SceRtcTick *timestamp,
    History4gToken *outToken, unsigned char mode)
{
	if (mode == 1) {
		return _loadHistoryDataForNear(timestamp, outToken);
	}
	return _loadHistoryDataForGame(titleId, timestamp, outToken);
}

HistoryScanManager::HistoryScanManager()
	: m_token(),
	  m_fileMgr(),
	  m_fileForGame(),
	  m_sessionMutexRes(-1),
	  m_dataMutexRes(-1)
{
}

inline HistoryScanManager::~HistoryScanManager()
{
}

HistoryScanManager *HistoryScanManager::GetInstance()
{
	return &s_historyScanManager;
}
