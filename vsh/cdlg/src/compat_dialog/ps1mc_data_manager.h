/*
 * SceCompatDialogPlugin (vs0:sys/external/libcdlg_compat.suprx):
 * PS1 Memory Card data manager (0x810284D6..0x810290A2).
 */
#ifndef PS1MC_DATA_MANAGER_H
#define PS1MC_DATA_MANAGER_H

#include <scetypes.h>
#include <std/string>
#include <std/memory>
#include <graphics/surface/surface.h>

static const SceInt32 kPs1McMaxBlocks = 15;
static const SceInt32 kPs1McIconFrames = 3;

/* Raw 928-byte block descriptor returned by cbMcReadBlocks */
struct Ps1McRawBlock {
	SceUInt8 iconFrames[kPs1McIconFrames][256];	/* +0x000..0x2FF */
	SceUInt16 headerMagic;				/* +0x300 */
	SceUInt8 iconFlag;				/* +0x302 (0x11/0x12/0x13) */
	SceUInt8 blockCount;				/* +0x303 */
	char sjisTitle[64];				/* +0x304..0x343 */
	SceUInt8 headerGapA[14];			/* +0x344..0x351 */
	char pocketMarker;				/* +0x352 ('M' = PocketStation) */
	SceUInt8 headerGapB[13];			/* +0x353..0x35F */
	SceUInt16 clut[16];				/* +0x360..0x37F */
	char blockId[32];				/* +0x380..0x39F */
};

typedef char Ps1McRawBlockSizeCheck[sizeof(Ps1McRawBlock) == 928 ? 1 : -1];

struct Ps1McGameHeader {
	paf::string title;				/* +0x00 */
	paf::string id;					/* +0x0C */
	SceInt32 flag;					/* +0x18 */
};

typedef char Ps1McGameHeaderSizeCheck[sizeof(Ps1McGameHeader) == 28 ? 1 : -1];

struct Ps1McSlotData {
	Ps1McSlotData()
		: title()
		, id()
		, flag(0)
		, blockCount(0)
	{
	}

	paf::string title;				/* +0x000 */
	paf::string id;					/* +0x00C */
	SceInt32 flag;					/* +0x018 */
	SceInt16 blockCount;				/* +0x01C */
	SceInt16 blockCountAlign;			/* +0x01E */
	paf::string blockNames[kPs1McMaxBlocks];	/* +0x020 (180B) */
	paf::string blockTitles[kPs1McMaxBlocks];	/* +0x0D4 (180B) */
	SceInt16 blockSizes[kPs1McMaxBlocks];		/* +0x188 (30B) */
	SceUInt16 blockSizesAlign;			/* +0x1A6 */
	paf::intrusive_ptr<paf::graph::Surface>
		blockIcons[kPs1McMaxBlocks][kPs1McIconFrames];	/* +0x1A8 (180B) */
	SceInt32 blockAnimType[kPs1McMaxBlocks];	/* +0x25C (60B) */
	SceUInt8 isPocketStation[kPs1McMaxBlocks];	/* +0x298 (15B) */
	SceUInt8 pocketAlign;				/* +0x2A7 */
};

typedef char Ps1McSlotDataSizeCheck[sizeof(Ps1McSlotData) == 680 ? 1 : -1];

class Ps1McDataManager {
public:
	static SceInt32 Create(void);
	static void Destroy(void);
	static Ps1McDataManager *Instance(void);

	SceInt32 Init(void);
	void ClearSlotData(Ps1McSlotData *slot);
	SceInt32 GetGameCount(void) const;
	SceInt32 GetGameInfo(Ps1McGameHeader *outInfo, SceInt32 index);
	SceInt32 LoadSlotData(Ps1McSlotData *outSlot, SceInt32 gameIndex);
	SceInt32 CopyBlock(SceInt32 dstSlot, const paf::string &blockName);
	SceInt32 DeleteBlock(SceInt32 slotIndex, const paf::string &blockName);
	SceInt32 IsBlockProtected(SceInt32 slotIndex, const paf::string &blockName);
	paf::string GetCurrentGameId(void) const;

	paf::string m_currentGameId;			/* +0x00 */
	SceInt32 m_gameCount;				/* +0x0C */
};

typedef char Ps1McDataManagerSizeCheck[sizeof(Ps1McDataManager) == 16 ? 1 : -1];

#endif /* PS1MC_DATA_MANAGER_H */
