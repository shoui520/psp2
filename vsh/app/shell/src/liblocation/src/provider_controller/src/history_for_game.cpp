/*
 * history_for_game.cpp: Persistent token history database.
 */
#define SHELL_SKIP_LSDB_KEYS_INIT
#include <stddef.h>
#include <scetypes.h>
#include <liblocation.h>
#include <rtc.h>
#include <std/string.h>
#include <kernel/iofilemgr.h>
#include <kernel/processmgr.h>
#include "provider_internal.h"
#include "history_for_game.h"

extern "C" SceUInt64 sceRtcGetAccumulativeTime(void);

#define HISTORY_4G_PATH "ur0:liblocation\\history\\history_for_game.dat"

namespace {

struct History4gIoCacheParam {
	SceSize dataCacheSize;
	SceSize lineSize;
	SceUInt32 wayNum;
	SceSize ioCacheSize;
	int mode;
	SceUInt32 mask;
	SceUInt32 reserved[2];
};

class History4gScopeTimer {
public:
	explicit History4gScopeTimer(const char *funcName)
		: m_funcName(funcName)
	{
		m_startTime = sceRtcGetAccumulativeTime();
	}

	~History4gScopeTimer()
	{
		SceUInt64 now = sceRtcGetAccumulativeTime();

		if (g_locationLogger != NULL) {
			float elapsedUs = (float)(now - m_startTime);

			g_locationLogger->Log(8, "[History4G] %s Took %0.4f msec.\n",
					      m_funcName, elapsedUs / 1000.0f);
		}
	}

private:
	const char *m_funcName;
	SceUInt64 m_startTime;
};

class History4gPowerLock {
public:
	History4gPowerLock()
	{
		int ret = sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);

		if (ret != 0 && g_locationLogger != NULL)
			g_locationLogger->Log(8, "[History4G][ERR] sceKernelPowerLock() result:0x%08x\n",
					      ret);
	}

	~History4gPowerLock()
	{
		int ret = sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);

		if (ret != 0 && g_locationLogger != NULL)
			g_locationLogger->Log(8, "[History4G][ERR] sceKernelPowerUnlock() result:0x%08x\n",
					      ret);
	}
};

static inline bool isValidIndexOffset(int offset)
{
	return offset >= HISTORY_4G_HEADER_SIZE &&
	       offset < HISTORY_4G_DATA_START_OFFSET &&
	       ((offset - HISTORY_4G_HEADER_SIZE) % HISTORY_4G_INDEX_SIZE) == 0;
}

static inline bool isValidDataBlockOffset(int offset)
{
	return offset >= HISTORY_4G_DATA_START_OFFSET &&
	       offset < HISTORY_4G_DATA_END_OFFSET &&
	       ((offset - HISTORY_4G_DATA_START_OFFSET) % HISTORY_4G_DATA_BLOCK_SIZE) == 0;
}

static inline int calcNumBlocks(int size)
{
	int numBlocks = size / HISTORY_4G_DATA_PAYLOAD_SIZE;

	if ((size % HISTORY_4G_DATA_PAYLOAD_SIZE) > 0)
		numBlocks++;
	return numBlocks;
}

} /* namespace */

inline int HistoryForGame::ReadHeader()
{
	int ret = sceIoPread(m_fd, &m_header, sizeof(m_header), 0);

	if (ret < (int)sizeof(m_header)) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "[History4G][ERR] sceIoPread() result=0x%08x\n", ret);
		if (ret < 0)
			return 10;
		return ret;
	}
	return 0;
}

inline int HistoryForGame::WriteHeader()
{
	int ret = sceIoPwrite(m_fd, &m_header, sizeof(m_header), 0);

	if (ret < (int)sizeof(m_header)) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "[History4G][ERR] sceIoPwrite() result=0x%08x\n", ret);
		if (ret < 0)
			return 10;
		return ret;
	}
	return 0;
}

inline int HistoryForGame::ReadIndex(int offset, History4gIndex *outIdx)
{
	if (!isValidIndexOffset(offset)) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8,
					      "[History4G][ERR] ReadIndex() invalid Index link. offset=0x%x\n",
					      offset);
		return 6;
	}
	int ret = sceIoPread(m_fd, outIdx, sizeof(*outIdx), (SceOff)offset);

	if (ret < (int)sizeof(*outIdx)) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "[History4G][ERR] sceIoPread() result=0x%08x\n", ret);
		if (ret < 0)
			return 8;
		return ret;
	}
	return 0;
}

inline int HistoryForGame::WriteIndex(int offset, const History4gIndex *idx)
{
	if (!isValidIndexOffset(offset)) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8,
					      "[History4G][ERR] WriteIndex() invalid Index link. offset=0x%x\n",
					      offset);
		return 6;
	}
	int ret = sceIoPwrite(m_fd, idx, sizeof(*idx), (SceOff)offset);

	if (ret < (int)sizeof(*idx)) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "[History4G][ERR] sceIoPwrite() result=0x%08x\n", ret);
		if (ret < 0)
			return 9;
		return ret;
	}
	return 0;
}

inline int HistoryForGame::ReadDataBlock(int offset, History4gDataBlock *outBlock)
{
	if (!isValidDataBlockOffset(offset)) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8,
					      "[History4G][ERR] ReadDataBlock() invalid DataBlock link. offset=0x%x\n",
					      offset);
		return 7;
	}
	int ret = sceIoPread(m_fd, outBlock, sizeof(*outBlock), (SceOff)offset);

	if (ret < (int)sizeof(*outBlock)) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "[History4G][ERR] sceIoPread() result=0x%08x\n", ret);
		if (ret < 0)
			return 8;
		return ret;
	}
	return 0;
}

inline int HistoryForGame::WriteDataBlock(int offset, const History4gDataBlock *block)
{
	if (!isValidDataBlockOffset(offset)) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8,
					      "[History4G][ERR] WriteDataBlock() invalid DataBlock link. offset=0x%x\n",
					      offset);
		return 7;
	}
	int ret = sceIoPwrite(m_fd, block, sizeof(*block), (SceOff)offset);

	if (ret < (int)sizeof(*block)) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "[History4G][ERR] sceIoPwrite() result=0x%08x\n", ret);
		if (ret < 0)
			return 9;
		return ret;
	}
	return 0;
}

inline int HistoryForGame::ReadDataBlockNext(int offset, int *outNext)
{
	if (!isValidDataBlockOffset(offset)) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8,
					      "[History4G][ERR] ReadDataBlockNext() invalid DataBlock link. offset=0x%x\n",
					      offset);
		return 7;
	}
	int ret = sceIoPread(m_fd, outNext, sizeof(*outNext),
			     (SceOff)(offset + HISTORY_4G_DATA_PAYLOAD_SIZE));

	if ((SceSize)ret < sizeof(*outNext)) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "[History4G][ERR] sceIoPread() result=0x%08x\n", ret);
		if (ret < 0)
			return 8;
		return ret;
	}
	return 0;
}

inline int HistoryForGame::WriteDataBlockNext(int offset, int nextOffset)
{
	if (!isValidDataBlockOffset(offset)) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8,
					      "[History4G][ERR] WriteDataBlockNext() invalid DataBlock link. offset=0x%x\n",
					      offset);
		return 7;
	}
	int ret = sceIoPwrite(m_fd, &nextOffset, sizeof(nextOffset),
			      (SceOff)(offset + HISTORY_4G_DATA_PAYLOAD_SIZE));

	if ((SceSize)ret < sizeof(nextOffset)) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "[History4G][ERR] sceIoPwrite() result=0x%08x\n", ret);
		if (ret < 0)
			return 9;
		return ret;
	}
	return 0;
}

void HistoryForGame::DumpHeaderInfo()
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "[History4G] header basic info\n");
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "[History4G] free_index_num      : %d\n",
				      m_header.freeIndexNum);
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "[History4G] uninitialized_top   : 0x%x\n",
				      m_header.uninitializedTop);
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "[History4G] free_block_num      : %d\n",
				      m_header.freeBlockNum);
}

int HistoryForGame::Open()
{
	History4gScopeTimer timer("Open");

	if (m_fd >= 0) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "[History4G][ERR] Open() already open. \n");
		return 0;
	}

	SceIoStat stat;
	int ret = sceIoGetstat(HISTORY_4G_PATH, &stat);

	if (ret == (int)0x80010002U) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "[History4G][ERR] file not exist. \n");
		return (int)0x80010002U;
	}
	if (ret != 0) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "[History4G][ERR] sceIoGetstat error:0x%x\n", ret);
		return ret;
	}

	m_fd = sceIoOpen(HISTORY_4G_PATH, SCE_O_RDWR | 0x10000, 6);
	if (m_fd < 0) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "[History4G][ERR] sceIoOpen error:0x%x\n", m_fd);
		ret = m_fd;
	} else {
		History4gIoCacheParam ioctlArg;

		sce_paf_memset(&ioctlArg, 0, sizeof(ioctlArg));
		ioctlArg.ioCacheSize = 4096;
		ioctlArg.mask = 8;
		sceIoIoctl(m_fd, 0x1001, &ioctlArg, sizeof(ioctlArg), NULL, 0);

		ret = ReadHeader();
		if (ret != 0) {
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8,
						      "[History4G][ERR] ReadHeader() failed:0x%08x\n",
						      ret);
			return 3;
		}

		SceUInt32 check = locationCalcChecksum(&m_header, sizeof(m_header) - 4, 0);

		if (m_header.checksum != check) {
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8,
						      "[History4G][ERR] invalid checksum m_header.GetCheckSum():0x%08x, check:0x%08x\n",
						      m_header.checksum, check);
			ret = 3;
		}
		if (m_header.freeBlockNum > HISTORY_4G_MAX_BLOCKS) {
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8,
						      "[History4G][ERR] invalid free block num:0x%08x\n",
						      m_header.freeBlockNum);
			ret = 3;
		}
		if (!isValidDataBlockOffset(m_header.uninitializedTop) &&
		    m_header.uninitializedTop != HISTORY_4G_DATA_END_OFFSET) {
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8,
						      "[History4G][ERR] invalid uninitialized_top=%d\n",
						      m_header.uninitializedTop);
			ret = 3;
		}
		if (m_header.freeIndexNum < 0 || m_header.freeIndexNum > HISTORY_4G_MAX_INDICES) {
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8,
						      "[History4G][ERR] invalid free index num:0x%08x\n",
						      m_header.freeIndexNum);
			ret = 3;
		}
		if (m_header.version != HISTORY_4G_VERSION) {
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8,
						      "[History4G][ERR] invalid version:0x%08x\n",
						      m_header.version);
			ret = 3;
		}
		if (m_header.id != HISTORY_4G_MAGIC) {
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8,
						      "[History4G][ERR] invalid id id:0x%08x\n",
						      m_header.id);
			ret = 3;
		} else if (ret == 0) {
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8, "[History4G] Header check OK.\n");
			DumpHeaderInfo();
		}
	}
	return ret;
}

int HistoryForGame::Close()
{
	int ret = 0;

	if (m_fd >= 0) {
		ret = sceIoClose(m_fd);
		if (ret != 0 && g_locationLogger != NULL)
			g_locationLogger->Log(8, "[History4G][ERR] sceIoClose() return=0x%08x\n",
					      ret);
		m_fd = -1;
	}
	return ret;
}

int HistoryForGame::FileCreate()
{
	int ret = 0;
	History4gScopeTimer timer("FileCreate");

	if (m_fd >= 0) {
		ret = sceIoClose(m_fd);
		if (ret != 0) {
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8,
						      "[History4G][ERR] sceIoClose() return=0x%08x\n",
						      ret);
			return ret;
		}
	}

	char dirPath[128];
	const char *p = HISTORY_4G_PATH;

	for (;;) {
		char *slash = sce_paf_strchr(p, '\\');

		if (slash == NULL)
			break;

		int dirPathSize = (int)(slash - HISTORY_4G_PATH);

		if (dirPathSize >= 127) {
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8,
						      "[History4G][ERR] FileCreate mkdir[%s] dirPathSize[%d] path too long.\n ",
						      dirPath, dirPathSize);
			return 12;
		}
		sce_paf_memcpy(dirPath, HISTORY_4G_PATH, (SceSize)dirPathSize);
		dirPath[dirPathSize] = '\0';
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8,
					      "[History4G] FileCreate mkdir[%s] dirPathSize[%d]\n",
					      dirPath, dirPathSize);
		sceIoMkdir(dirPath, 6);
		p = slash + 1;
	}

	m_fd = sceIoOpen(HISTORY_4G_PATH,
			 SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC | 0x10000, 6);
	if (m_fd < 0) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "[History4G][ERR] sceIoOpen() return=0x%08x\n",
					      ret);
	} else {
		m_header.id = HISTORY_4G_MAGIC;
		m_header.version = HISTORY_4G_VERSION;
		m_header.freeIndexNum = HISTORY_4G_MAX_INDICES;
		m_header.freeIndexTop = HISTORY_4G_HEADER_SIZE;
		m_header.usedIndexTop = -1;
		m_header.usedIndexEnd = -1;
		m_header.uninitializedTop = HISTORY_4G_DATA_START_OFFSET;
		m_header.freeBlockNum = HISTORY_4G_MAX_BLOCKS;
		m_header.freeBlockTop = HISTORY_4G_DATA_START_OFFSET;
		m_header.checksum = locationCalcChecksum(&m_header, sizeof(m_header) - 4, 0);

		SceSSize written = sceIoWrite(m_fd, &m_header, sizeof(m_header));

		if (written < (SceSSize)sizeof(m_header)) {
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8,
						      "[History4G][ERR] write Header failed. sceIoWrite() return=0x%08x\n",
						      written);
			int closeRet = sceIoClose(m_fd);

			if (g_locationLogger != NULL)
				g_locationLogger->Log(8,
						      "[History4G][ERR] sceIoClose() return=0x%08x\n",
						      closeRet);
			return closeRet;
		}

		int nextOff = HISTORY_4G_HEADER_SIZE + HISTORY_4G_INDEX_SIZE;
		int prevOff = HISTORY_4G_HEADER_SIZE - HISTORY_4G_INDEX_SIZE;

		for (int i = 0; i < HISTORY_4G_MAX_INDICES; i++) {
			History4gIndex idx;

			sce_paf_memset(idx.titleId, 0, sizeof(idx.titleId));
			sce_paf_strncpy(idx.titleId, "", sizeof(idx.titleId));
			SceRtcTick zeroTick;

			zeroTick.tick = 0;
			idx.timestamp = zeroTick;
			idx.blockOffset = -1;
			idx.tokenSize = 0;
			idx.nextOffset = (i == HISTORY_4G_MAX_INDICES - 1) ? -1 : nextOff;
			idx.prevOffset = (i == 0) ? -1 : prevOff;
			idx.checksum = locationCalcChecksum(&idx, sizeof(idx) - 4, 0);

			SceSSize idxWritten = sceIoWrite(m_fd, &idx, sizeof(idx));

			if (idxWritten < (SceSSize)sizeof(idx)) {
				if (g_locationLogger != NULL)
					g_locationLogger->Log(8,
							      "[History4G][ERR] write Index[%d] failed.  sceIoWrite() return:0x%08x\n",
							      i, idxWritten);
				int closeRet = sceIoClose(m_fd);

				if (g_locationLogger != NULL)
					g_locationLogger->Log(8,
							      "[History4G][ERR] sceIoClose() return=0x%08x\n",
							      closeRet);
				return (int)idxWritten;
			}
			ret = 0;
			nextOff += HISTORY_4G_INDEX_SIZE;
			prevOff += HISTORY_4G_INDEX_SIZE;
		}
	}
	return ret;
}

int HistoryForGame::RemoveFile()
{
	if (m_fd >= 0) {
		int closeRet = sceIoClose(m_fd);

		if (closeRet != 0 && g_locationLogger != NULL)
			g_locationLogger->Log(8, "[History4G][ERR] sceIoClose() return=0x%08x\n",
					      closeRet);
		m_fd = -1;
	}
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "[History4G] remove file\n");

	int ret = sceIoRemove(HISTORY_4G_PATH);

	if (ret != 0 && g_locationLogger != NULL)
		g_locationLogger->Log(8, "[History4G][ERR] sceIoRemove() return=0x%08x\n", ret);
	return ret;
}

int HistoryForGame::LoadToken(const char *titleId, const SceRtcTick *timestamp,
			      History4gToken *outToken)
{
	History4gScopeTimer timer("LoadToken");
	int offset = m_header.usedIndexTop;
	int endOffset = m_header.usedIndexEnd;
	int idxCount = 0;
	bool found = false;
	int ret = 0;

	if (m_fd < 0) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "[History4G][ERR] file not open.\n");
		return 11;
	}

	History4gIndex idx;

	if (isValidIndexOffset(offset) && isValidIndexOffset(endOffset)) {
		for (;;) {
			ret = ReadIndex(offset, &idx);
			if (ret != 0)
				return ret;
			if (timestamp->tick == idx.timestamp.tick &&
			    sce_paf_strncmp(titleId, idx.titleId, sizeof(idx.titleId)) == 0) {
				found = true;
				break;
			}
			if (offset == endOffset)
				break;
			idxCount++;
			offset = idx.nextOffset;
			if (idxCount > HISTORY_4G_MAX_INDICES) {
				if (g_locationLogger != NULL)
					g_locationLogger->Log(8,
							      "[History4G][ERR] infinite loop detected.\n");
				return 10;
			}
		}
	}

	if (!found) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "[History4G] not found. idxCount=%d\n", idxCount);
		return 1;
	}

	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "[History4G] found. offset=0x%08x, idxCount=%d\n",
				      offset, idxCount);

	if (ret == 0) {
		int remaining = idx.tokenSize;
		int blockOffset = idx.blockOffset;
		SceUInt32 checksum = 0;

		outToken->data = new (g_locationHeap) unsigned char[remaining];
		if (outToken->data == NULL) {
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8,
						      "[History4G][ERR] couldn't allocate token.token. size=%d\n",
						      remaining);
			return 2;
		}
		outToken->size = remaining;

		int numBlocks = calcNumBlocks(remaining);
		int outOff = 0;

		for (int i = 0; i < numBlocks; i++) {
			History4gDataBlock block;

			ret = ReadDataBlock(blockOffset, &block);
			if (ret != 0)
				return ret;
			checksum = locationCalcChecksum(&block, sizeof(block), checksum);

			SceSize copySize = HISTORY_4G_DATA_PAYLOAD_SIZE;

			if (i == numBlocks - 1)
				copySize = (SceSize)remaining;
			sce_paf_memcpy(outToken->data + outOff, block.data, copySize);
			blockOffset = block.nextOffset;
			remaining -= (int)copySize;
			outOff += HISTORY_4G_DATA_PAYLOAD_SIZE;
		}

		SceUInt32 finalCheck = locationCalcChecksum(&idx, sizeof(idx) - 4, checksum);

		if (finalCheck != idx.checksum) {
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8,
						      "[History4G][ERR] checksum invalid. idx.GetCheckSum()=0x%08x, check=0x%08x\n",
						      idx.checksum, finalCheck);
			return 10;
		}
	}
	return ret;
}

int HistoryForGame::CalcEntryChecksum(const History4gIndex *idx, SceUInt32 *outChecksum)
{
	int blockOffset = idx->blockOffset;
	int numBlocks = calcNumBlocks(idx->tokenSize);
	SceUInt32 checksum = 0;

	for (int i = 0; i < numBlocks; i++) {
		History4gDataBlock block;
		int ret = ReadDataBlock(blockOffset, &block);

		if (ret != 0)
			return ret;
		checksum = locationCalcChecksum(&block, sizeof(block), checksum);
		blockOffset = block.nextOffset;
	}
	*outChecksum = locationCalcChecksum(idx, sizeof(*idx) - 4, checksum);
	return 0;
}

int HistoryForGame::InitBlocks(int numBlocks)
{
	int maxBlocks = HISTORY_4G_DATA_END_OFFSET -
			(m_header.uninitializedTop / HISTORY_4G_DATA_BLOCK_SIZE);

	if (numBlocks > maxBlocks)
		numBlocks = maxBlocks;

	int offset = m_header.uninitializedTop;

	for (int i = 0; i < numBlocks; i++) {
		History4gDataBlock block;

		sce_paf_memset(&block, 0, sizeof(block));
		block.nextOffset = (i == numBlocks - 1) ? m_header.freeBlockTop
							: (offset + HISTORY_4G_DATA_BLOCK_SIZE);

		int ret = WriteDataBlock(offset, &block);

		if (ret != 0)
			return ret;
		offset = block.nextOffset;
	}

	m_header.freeBlockTop = m_header.uninitializedTop;
	m_header.uninitializedTop = m_header.uninitializedTop +
				    HISTORY_4G_DATA_BLOCK_SIZE * numBlocks;
	m_header.checksum = locationCalcChecksum(&m_header, sizeof(m_header) - 4, 0);

	int ret = WriteHeader();

	if (ret == 0 && g_locationLogger != NULL)
		g_locationLogger->Log(8, "[History4G] InitBlocks() num_blocks=%d\n", numBlocks);
	return ret;
}

int HistoryForGame::DeleteEntry(int offset)
{
	bool isHead = true;
	bool isTail = true;
	History4gIndex idx;

	ReadIndex(offset, &idx);
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "[History4G] TitleID=%s, timestamp=0x%016llx\n",
				      idx.titleId, idx.timestamp.tick);

	int numBlocks = calcNumBlocks(idx.tokenSize);
	History4gIndex prevIdx;

	if (offset != m_header.usedIndexTop) {
		isHead = false;
		int ret = ReadIndex(idx.prevOffset, &prevIdx);

		if (ret != 0)
			return ret;
	}

	History4gIndex nextIdx;

	if (offset != m_header.usedIndexEnd) {
		isTail = false;
		int ret = ReadIndex(idx.nextOffset, &nextIdx);

		if (ret != 0)
			return ret;
	}

	History4gIndex freeIdx;

	sce_paf_memset(freeIdx.titleId, 0, sizeof(freeIdx.titleId));
	sce_paf_strncpy(freeIdx.titleId, "", sizeof(freeIdx.titleId));
	SceRtcTick zeroTick;

	zeroTick.tick = 0;
	freeIdx.timestamp = zeroTick;
	freeIdx.blockOffset = 0;
	freeIdx.tokenSize = 0;
	freeIdx.nextOffset = m_header.freeIndexTop;
	freeIdx.prevOffset = 0;
	freeIdx.checksum = locationCalcChecksum(&freeIdx, sizeof(freeIdx) - 4, 0);

	m_header.freeIndexTop = offset;
	m_header.id = HISTORY_4G_MAGIC_MODIFYING;

	History4gPowerLock powerLock;

	WriteHeader();
	WriteIndex(offset, &freeIdx);

	if (isHead) {
		m_header.usedIndexTop = idx.nextOffset;
	} else {
		prevIdx.nextOffset = idx.nextOffset;
		SceUInt32 prevCsum = 0;
		int ret = CalcEntryChecksum(&prevIdx, &prevCsum);

		if (ret != 0)
			return ret;
		prevIdx.checksum = prevCsum;
		ret = WriteIndex(idx.prevOffset, &prevIdx);
		if (ret != 0)
			return ret;
	}

	if (isTail) {
		m_header.usedIndexEnd = idx.prevOffset;
	} else {
		nextIdx.prevOffset = idx.prevOffset;
		SceUInt32 nextCsum = 0;
		int ret = CalcEntryChecksum(&nextIdx, &nextCsum);

		if (ret != 0)
			return ret;
		/* Sony original writes checksum to prevIdx instead of nextIdx. */
		prevIdx.checksum = nextCsum;
		ret = WriteIndex(idx.nextOffset, &nextIdx);
		if (ret != 0)
			return ret;
	}

	if (isTail && isHead) {
		m_header.usedIndexTop = -1;
		m_header.usedIndexEnd = -1;
	}

	int lastBlock = idx.blockOffset;

	for (int i = 0; i < numBlocks - 1; i++) {
		int ret = ReadDataBlockNext(lastBlock, &lastBlock);

		if (ret != 0)
			return ret;
	}

	int ret = WriteDataBlockNext(lastBlock, m_header.freeBlockTop);

	if (ret != 0)
		return ret;

	m_header.id = HISTORY_4G_MAGIC;
	m_header.freeIndexNum++;
	m_header.freeBlockNum += numBlocks;
	m_header.freeBlockTop = idx.blockOffset;
	m_header.checksum = locationCalcChecksum(&m_header, sizeof(m_header) - 4, 0);

	ret = WriteHeader();
	if (ret != 0)
		return ret;

	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "[History4G] deleted a entry. num of freed blocks=%d\n",
				      numBlocks);
	return ret;
}

int HistoryForGame::SearchDelCandidate(int numBlocks, int *outOffsets, int maxOut, int *outCount)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8,
				      "[History4G] SearchDelCandidate() requested numBlocks=%d\n",
				      numBlocks);

	History4gScopeTimer timer("SearchDelCandidate");
	int offset = m_header.usedIndexEnd;
	int topOffset = m_header.usedIndexTop;
	int entryCount = 0;

	if (outOffsets == NULL)
		return 12;

	int ret = 0;

	sce_paf_memset(&m_del, 0, sizeof(m_del));

	if (isValidIndexOffset(offset) && isValidIndexOffset(topOffset) && topOffset != offset) {
		for (;;) {
			if (entryCount >= HISTORY_4G_MAX_INDICES) {
				if (g_locationLogger != NULL)
					g_locationLogger->Log(8,
							      "[History4G][ERR] infinite loop detected.\n");
				return 5;
			}

			History4gIndex idx;

			ret = ReadIndex(offset, &idx);
			if (ret != 0)
				return ret;

			SceRtcTick entryTick = idx.timestamp;
			SceRtcTick addedTick;

			sceRtcTickAddDays(&addedTick, &entryTick, 14);

			m_del.expiredOffsets[m_del.expiredCount] = offset;
			m_del.expiredCount++;
			if (m_del.expiredCount >= numBlocks)
				break;
			offset = idx.prevOffset;
			entryCount++;
			if (topOffset == offset)
				break;
		}
	}

	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "[History4G] entryCount=%d\n", entryCount);

	*outCount = 0;
	if (m_del.expiredCount > 0) {
		for (int i = 0; i < m_del.expiredCount; i++) {
			if (*outCount > maxOut)
				break;
			outOffsets[*outCount] = m_del.expiredOffsets[i];
			(*outCount)++;
		}
	} else if (m_del.groupCount != 0) {
		History4gTitleGroup *best = &m_del.groups[0];

		for (int i = 0; i < m_del.groupCount; i++) {
			if (best->count < m_del.groups[i].count)
				best = &m_del.groups[i];
		}
		for (int i = 0; i < 4; i++) {
			if (i >= maxOut)
				break;
			outOffsets[*outCount] = best->offsets[i];
			(*outCount)++;
		}
	}
	return ret;
}

int HistoryForGame::EnsureFreeSpace(int numBlocks)
{
	int ret = 0;
	int candidates[7] = { 0 };

	while (numBlocks > m_header.freeBlockNum) {
		int foundCount = 0;

		ret = SearchDelCandidate(numBlocks - m_header.freeBlockNum, candidates, 7,
					 &foundCount);
		if (ret != 0)
			return ret;
		if (foundCount == 0) {
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8,
						      "[History4G][ERR] SearchDelCandidate() seem to failed.\n");
			break;
		}
		for (int i = 0; i < foundCount; i++) {
			int prevFree = m_header.freeBlockNum;

			ret = DeleteEntry(candidates[i]);
			if (prevFree == m_header.freeBlockNum) {
				if (g_locationLogger != NULL)
					g_locationLogger->Log(8,
							      "[History4G][ERR] DeleteEntry() seem to failed.\n");
				return 10;
			}
			if (ret != 0)
				return ret;
			if (numBlocks <= m_header.freeBlockNum)
				break;
		}
	}

	if (m_header.freeIndexNum == 0) {
		int foundCount = 0;

		ret = SearchDelCandidate(1, candidates, 7, &foundCount);
		if (ret != 0)
			return ret;
		if (foundCount > 0) {
			int prevFree = m_header.freeBlockNum;

			ret = DeleteEntry(candidates[0]);
			if (ret != 0)
				return ret;
			if (prevFree == m_header.freeBlockNum) {
				if (g_locationLogger != NULL)
					g_locationLogger->Log(8,
							      "[History4G][ERR] DeleteEntry() seem to failed.\n");
				return 10;
			}
		}
	}

	int initedBlocks = (m_header.uninitializedTop - HISTORY_4G_DATA_START_OFFSET) /
			   HISTORY_4G_DATA_BLOCK_SIZE;

	if (initedBlocks != HISTORY_4G_MAX_BLOCKS) {
		int readyBlocks = m_header.freeBlockNum - (HISTORY_4G_MAX_BLOCKS - initedBlocks);

		if (readyBlocks < numBlocks)
			ret = InitBlocks(numBlocks - readyBlocks);
	}
	return ret;
}

int HistoryForGame::SaveToken(const char *titleId, const SceRtcTick *timestamp,
			      const History4gToken *token)
{
	History4gScopeTimer timer("SaveToken");
	int numBlocks = calcNumBlocks(token->size);

	if (m_fd < 0) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "[History4G][ERR] file not open.\n");
		return 11;
	}

	int ret = EnsureFreeSpace(numBlocks);

	if (ret != 0)
		return ret;

	int newIdxOffset = m_header.freeIndexTop;
	History4gIndex idx;

	ret = ReadIndex(newIdxOffset, &idx);
	if (ret != 0)
		return ret;

	int nextFreeIdx = idx.nextOffset;
	int blockOffset = m_header.freeBlockTop;
	SceUInt32 checksum = 0;
	int dataPos = 0;

	for (int i = 0; i < numBlocks; i++) {
		History4gDataBlock block;

		ret = ReadDataBlock(blockOffset, &block);
		if (ret != 0)
			return ret;

		SceSize copySize = HISTORY_4G_DATA_PAYLOAD_SIZE;

		/* Sony original compares i == numBlocks. */
		if (i == numBlocks)
			copySize = (SceSize)token->size % HISTORY_4G_DATA_PAYLOAD_SIZE;

		sce_paf_memcpy(block.data, token->data + dataPos, copySize);
		checksum = locationCalcChecksum(&block, sizeof(block), checksum);

		ret = WriteDataBlock(blockOffset, &block);
		if (ret != 0)
			return ret;

		blockOffset = block.nextOffset;
		dataPos += HISTORY_4G_DATA_PAYLOAD_SIZE;
	}

	int oldHeadOffset = m_header.usedIndexTop;

	m_header.id = HISTORY_4G_MAGIC_MODIFYING;
	m_header.freeIndexTop = nextFreeIdx;

	History4gPowerLock powerLock;

	ret = WriteHeader();
	if (ret != 0)
		return ret;

	m_header.usedIndexTop = newIdxOffset;
	if (isValidIndexOffset(oldHeadOffset)) {
		History4gIndex oldHead;

		ret = ReadIndex(oldHeadOffset, &oldHead);
		if (ret != 0)
			return ret;

		oldHead.prevOffset = newIdxOffset;

		SceUInt32 oldCsum = 0;

		ret = CalcEntryChecksum(&oldHead, &oldCsum);
		if (ret != 0)
			return ret;

		oldHead.checksum = oldCsum;
		ret = WriteIndex(oldHeadOffset, &oldHead);
		if (ret != 0)
			return ret;
	} else {
		m_header.usedIndexEnd = newIdxOffset;
	}

	sce_paf_memset(idx.titleId, 0, sizeof(idx.titleId));
	sce_paf_strncpy(idx.titleId, titleId, sizeof(idx.titleId));
	idx.timestamp = *timestamp;
	idx.blockOffset = m_header.freeBlockTop;
	idx.tokenSize = token->size;
	idx.nextOffset = oldHeadOffset;
	idx.prevOffset = 0;
	idx.checksum = locationCalcChecksum(&idx, sizeof(idx) - 4, checksum);

	ret = WriteIndex(newIdxOffset, &idx);
	if (ret != 0)
		return ret;

	m_header.id = HISTORY_4G_MAGIC;
	m_header.freeIndexNum--;
	m_header.freeIndexTop = nextFreeIdx;
	m_header.freeBlockNum -= numBlocks;
	m_header.freeBlockTop = blockOffset;
	m_header.checksum = locationCalcChecksum(&m_header, sizeof(m_header) - 4, 0);

	ret = WriteHeader();
	if (ret != 0)
		return ret;
	return ret;
}
