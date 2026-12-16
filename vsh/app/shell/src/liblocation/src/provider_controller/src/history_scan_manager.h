/*
 * history_scan_manager.h: Scan history file manager and HistoryScanManager singleton.
 */
#ifndef PROVIDER_HISTORY_SCAN_MANAGER_H
#define PROVIDER_HISTORY_SCAN_MANAGER_H

#include <stddef.h>
#include <scetypes.h>
#include <rtc.h>
#include <kernel/threadmgr.h>

#include "history_for_game.h"

#define HISTORY_SCAN_FILE_MAGIC		0x31304648U	/* "HF01" */
#define HISTORY_SCAN_FILE_VERSION	1U
#define HISTORY_SCAN_INDEX_NUM		300
#define HISTORY_SCAN_HEADER_SIZE	32
#define HISTORY_SCAN_INDEX_SIZE		20
#define HISTORY_SCAN_TOTAL_DATA_SIZE	153600U		/* 0x25800 */
#define HISTORY_SCAN_FILE_PATH		"ur0:liblocation\\history\\history_data.dat"

struct HistoryScanFileHeader {
	SceUInt32 id;			/* +0x00 */
	SceUInt32 version;		/* +0x04 */
	int indexNum;			/* +0x08 */
	int headIndex;			/* +0x0c */
	int tailIndex;			/* +0x10 */
	unsigned int emptySize;		/* +0x14 */
	unsigned int totalDataSize;	/* +0x18 */
};

#pragma pack(push, 4)
struct HistoryScanIndexEntry {
	SceRtcTick timestamp;		/* +0x00 */
	unsigned int offset;		/* +0x08 */
	unsigned int size;		/* +0x0c */
	SceUInt32 checksum;		/* +0x10 */
};
#pragma pack(pop)

class HistoryScanFileManager {
public:
	HistoryScanFileManager();
	virtual ~HistoryScanFileManager();

	int OpenFile(const char *path);
	int CloseFile();
	int SaveScanInfo(SceRtcTick timestamp, const void *data, unsigned int size);
	int AllocLoadScanInfo(const SceRtcTick *searchKey, SceRtcTick *outTimestamp,
	    void **outData, SceSize *outSize);
	int RemoveFile(const char *path);

private:
	int WriteHeader(const HistoryScanFileHeader *header);
	int InitFile(const HistoryScanFileHeader *header);
	int _CreateFile(const char *path, int flags, SceMode mode);
	int ReadHeader(HistoryScanFileHeader *outHeader);
	int _OpenFile(const char *path, int flags, SceMode mode);
	int _CloseFile();
	int WriteFlush();
	int WriteTableDataToHead(const SceRtcTick *timestamp, unsigned int offset,
	    const void *data, unsigned int size);
	int ReadTableData(HistoryScanIndexEntry *outEntry);
	int WriteScanInfo(const void *data, SceSize size, unsigned int *outOffset);
	int RemoveOldScanInfo(unsigned int requiredSize);
	int ReadScanInfo(unsigned int offset, void *buf, SceSize size, SceUInt32 expectedSum);
	int SearchTable(int searchMode, SceRtcTick searchKey, HistoryScanIndexEntry *outEntry);

	SceUID m_fd;			/* +0x04 */
	SceKernelLwMutexWork m_mutex;	/* +0x08 */
	int m_openCount;		/* +0x28 */
	int m_indexNum;			/* +0x2c */
	int m_headIndex;		/* +0x30 */
	int m_tailIndex;		/* +0x34 */
	unsigned int m_emptySize;	/* +0x38 */
	unsigned int m_totalDataSize;	/* +0x3c */
	int m_dirty;			/* +0x40 */
	int m_fileSize;			/* +0x44 */
};

struct HistoryScanTokenBuf : public History4gToken {
	HistoryScanTokenBuf()
	{
		data = NULL;
		size = 0;
	}
	~HistoryScanTokenBuf()
	{
		if (data != NULL) {
			delete[] data;
		}
	}
};

class HistoryScanManager {
public:
	static HistoryScanManager *GetInstance();

	HistoryScanManager();
	virtual ~HistoryScanManager();

	int Init();
	int Term();
	int SetMode(int mode);
	int GetMode() const { return m_mode; }
	int SetToken(const void *data, SceSize size);
	int SaveHistory(const char *titleId, SceRtcTick timestamp, unsigned char mode);
	int LoadHistoryData(const char *titleId, const SceRtcTick *timestamp,
	    History4gToken *outToken, unsigned char mode);

private:
	int CheckOperation(int modeMask);
	int OpenHistoryFile();
	int _saveHistoryForGame(const char *titleId, SceRtcTick timestamp);
	int _saveHistoryForNear(const char *titleId, SceRtcTick timestamp);
	int _loadHistoryDataForGame(const char *titleId, const SceRtcTick *timestamp,
	    History4gToken *outToken);
	int _loadHistoryDataForNear(const SceRtcTick *timestamp, History4gToken *outToken);

	int m_mode;				/* +0x004 */
	HistoryScanTokenBuf m_token;		/* +0x008 */
	HistoryScanFileManager m_fileMgr;	/* +0x010 (size 0x48) */
	HistoryForGame m_fileForGame;		/* +0x058 (size 0x1cc) */
	int m_sessionMutexRes;			/* +0x224 */
	SceKernelLwMutexWork m_sessionMutex;	/* +0x228 */
	int m_dataMutexRes;			/* +0x248 */
	SceKernelLwMutexWork m_dataMutex;	/* +0x250 */
};

#endif /* PROVIDER_HISTORY_SCAN_MANAGER_H */
