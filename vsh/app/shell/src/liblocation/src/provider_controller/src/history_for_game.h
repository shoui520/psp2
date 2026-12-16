/*
 * history_for_game.h: Persistent token history database (ur0:liblocation\history\history_for_game.dat).
 */
#ifndef PROVIDER_HISTORY_FOR_GAME_H
#define PROVIDER_HISTORY_FOR_GAME_H

#include <stddef.h>
#include <scetypes.h>
#include <rtc.h>

#define HISTORY_4G_MAGIC		0x67346468U	/* "hd4g" */
#define HISTORY_4G_MAGIC_MODIFYING	0x00646F6DU	/* "mod\0" */
#define HISTORY_4G_VERSION		0x100U
#define HISTORY_4G_MAX_INDICES		1000
#define HISTORY_4G_MAX_BLOCKS		4000
#define HISTORY_4G_HEADER_SIZE		40
#define HISTORY_4G_INDEX_SIZE		60
#define HISTORY_4G_DATA_PAYLOAD_SIZE	128
#define HISTORY_4G_DATA_BLOCK_SIZE	132
#define HISTORY_4G_DATA_START_OFFSET	60040		/* 40 + 1000 * 60 */
#define HISTORY_4G_DATA_END_OFFSET	588080		/* 60040 + 4000 * 132 */

SceUInt32 locationCalcChecksum(const void *data, SceSize size, SceUInt32 seed);

struct History4gHeader {
	SceUInt32 id;			/* +0x00 */
	SceUInt32 version;		/* +0x04 */
	int freeIndexNum;		/* +0x08 */
	int freeIndexTop;		/* +0x0c */
	int usedIndexTop;		/* +0x10 */
	int usedIndexEnd;		/* +0x14 */
	int uninitializedTop;		/* +0x18 */
	int freeBlockNum;		/* +0x1c */
	int freeBlockTop;		/* +0x20 */
	SceUInt32 checksum;		/* +0x24 */
};

#pragma pack(push, 4)
struct History4gIndex {
	char titleId[32];		/* +0x00 */
	SceRtcTick timestamp;		/* +0x20 */
	int blockOffset;		/* +0x28 */
	int tokenSize;			/* +0x2c */
	int nextOffset;			/* +0x30 */
	int prevOffset;			/* +0x34 */
	SceUInt32 checksum;		/* +0x38 */
};
#pragma pack(pop)

struct History4gDataBlock {
	unsigned char data[HISTORY_4G_DATA_PAYLOAD_SIZE];	/* +0x00 */
	int nextOffset;						/* +0x80 */
};

struct History4gToken {
	unsigned char *data;		/* +0x00 */
	int size;			/* +0x04 */
};

struct History4gTitleGroup {
	char titleId[32];		/* +0x00 */
	int count;			/* +0x20 */
	int offsets[5];			/* +0x24 */
};

struct History4gDelCandidate {
	History4gTitleGroup groups[7];	/* +0x000 (7 * 0x38 = 0x188) */
	int groupCount;			/* +0x188 */
	int expiredOffsets[4];		/* +0x18c */
	int expiredCount;		/* +0x19c */
};

class HistoryForGame {
public:
	HistoryForGame()
		: m_fd(-1)
	{
	}

	void DumpHeaderInfo();
	int Open();
	int Close();
	int FileCreate();
	int RemoveFile();
	int LoadToken(const char *titleId, const SceRtcTick *timestamp, History4gToken *outToken);
	int CalcEntryChecksum(const History4gIndex *idx, SceUInt32 *outChecksum);
	int InitBlocks(int numBlocks);
	int DeleteEntry(int offset);
	int SearchDelCandidate(int numBlocks, int *outOffsets, int maxOut, int *outCount);
	int EnsureFreeSpace(int numBlocks);
	int SaveToken(const char *titleId, const SceRtcTick *timestamp, const History4gToken *token);

private:
	int ReadHeader();
	int WriteHeader();
	int ReadIndex(int offset, History4gIndex *outIdx);
	int WriteIndex(int offset, const History4gIndex *idx);
	int ReadDataBlock(int offset, History4gDataBlock *outBlock);
	int WriteDataBlock(int offset, const History4gDataBlock *block);
	int ReadDataBlockNext(int offset, int *outNext);
	int WriteDataBlockNext(int offset, int nextOffset);

	SceUID m_fd;			/* +0x000 */
	History4gHeader m_header;	/* +0x004 */
	History4gDelCandidate m_del;	/* +0x02c (size 0x1a0) */
};

#endif /* PROVIDER_HISTORY_FOR_GAME_H */
