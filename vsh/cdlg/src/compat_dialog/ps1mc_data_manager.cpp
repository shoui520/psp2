/*
 * SceCompatDialogPlugin: PS1 Memory Card data manager
 * (0x810284D6..0x810290A2).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/string.h>
#include <common/char_encoding.h>
#include <common/encoded_string.h>
#include "compat_dialog_plugin.h"
#include "compat_menu_root.h"
#include "ps1_icon_texture.h"
#include "ps1mc_data_manager.h"

using namespace paf;

static Ps1McDataManager *s_mcDataMgr = NULL;
static string s_mcEmptyStr("");

/* 0x810284D6 */
__attribute__((noinline)) SceInt32 Ps1McDataManager::Init(void)
{
	SceInt32 count = g_compatConfig.cbMcGetGameCount();
	m_gameCount = count;
	if (count < 0)
		return count;

	char idBuf[12];
	char titleBuf[128];
	SceInt32 flag = 0;
	SceInt32 ret = g_compatConfig.cbMcGetGameInfo(0, idBuf, titleBuf, &flag);
	if (ret < 0)
		return ret;

	m_currentGameId = string(idBuf);
	return 0;
}

/* 0x8102856E */
SceInt32 Ps1McDataManager::Create(void)
{
	if (s_mcDataMgr != NULL)
		return 0;

	Ps1McDataManager *mgr = new Ps1McDataManager();
	if (mgr != NULL)
		mgr->m_currentGameId = "";
	s_mcDataMgr = mgr;
	if (mgr != NULL)
		return mgr->Init();
	return 0;
}

/* 0x810285C8 */
void Ps1McDataManager::Destroy(void)
{
	if (s_mcDataMgr != NULL) {
		delete s_mcDataMgr;
		s_mcDataMgr = NULL;
	}
}

/* 0x81028608 */
Ps1McDataManager *Ps1McDataManager::Instance(void)
{
	return s_mcDataMgr;
}

/* 0x81028614 */
void Ps1McDataManager::ClearSlotData(Ps1McSlotData *slot)
{
	slot->id = s_mcEmptyStr;
	slot->title = "";
	slot->flag = 0;
	slot->blockCount = 0;

	for (SceInt32 i = 0; i < kPs1McMaxBlocks; ++i) {
		slot->blockNames[i] = "";
		slot->blockTitles[i] = "";
		slot->blockSizes[i] = 0;
		slot->isPocketStation[i] = 0;
		for (SceInt32 f = 0; f < kPs1McIconFrames; ++f)
			slot->blockIcons[i][f].clear();
		slot->blockAnimType[i] = 0;
	}
}

/* 0x810286D6 */
SceInt32 Ps1McDataManager::GetGameCount(void) const
{
	return m_gameCount;
}

/* 0x810286DA */
SceInt32 Ps1McDataManager::GetGameInfo(Ps1McGameHeader *outInfo, SceInt32 index)
{
	outInfo->id = s_mcEmptyStr;
	outInfo->title = "";
	outInfo->flag = 0;

	char idBuf[12];
	char titleBuf[128];
	SceInt32 flag = 0;
	SceInt32 ret = g_compatConfig.cbMcGetGameInfo(index, idBuf, titleBuf, &flag);
	if (ret >= 0) {
		outInfo->id = string(idBuf);
		outInfo->title = string(titleBuf);
		outInfo->flag = flag;
	}
	return ret;
}

/* 0x810287C8 */
SceInt32 Ps1McDataManager::LoadSlotData(Ps1McSlotData *outSlot, SceInt32 gameIndex)
{
	Ps1IconTexture::Create(g_compatPlugin);
	Ps1IconTexture *iconTex = Ps1IconTexture::Instance();

	Ps1McGameHeader hdr;
	SceInt32 ret = GetGameInfo(&hdr, gameIndex);
	if (ret >= 0) {
		ret = g_compatConfig.cbMcOpenSlot(hdr.id.c_str(), hdr.flag);
		if (ret >= 0) {
			Ps1McRawBlock rawBlocks[kPs1McMaxBlocks];
			SceInt32 count = g_compatConfig.cbMcReadBlocks(2, rawBlocks);
			if (count < 0) {
				ret = count;
			} else {
				ClearSlotData(outSlot);
				outSlot->title = hdr.title;
				outSlot->id = hdr.id;
				outSlot->flag = hdr.flag;
				outSlot->blockCount = static_cast<SceInt16>(count);

				for (SceInt32 i = 0; i < count; ++i) {
					const Ps1McRawBlock &blk = rawBlocks[i];
					iconTex->SetPalette(1, 1, blk.clut);

					char idBuf[36];
					sce_paf_memset(idBuf, 0, 33);
					sce_paf_memcpy(idBuf, blk.blockId, 32);
					outSlot->blockNames[i] = string(idBuf);

					char sjisBuf[72];
					sce_paf_memset(sjisBuf, 0, 65);
					sce_paf_memcpy(sjisBuf, blk.sjisTitle, 64);

					common::SjisString sjis;
					ScePafMisc_FD631CC2(&sjis, sjisBuf);
					wstring wideTitle = ScePafMisc_F77AD7C3(&sjis);
					string utf8Title;
					common::Utf16ToUtf8(wideTitle, &utf8Title);
					outSlot->blockTitles[i] = utf8Title;

					outSlot->blockSizes[i] = static_cast<SceInt16>(blk.blockCount);

					if (blk.iconFlag == 0x12) {
						iconTex->CreateSurface(&outSlot->blockIcons[i][0], 16, 16, blk.iconFrames[0]);
						iconTex->CreateSurface(&outSlot->blockIcons[i][1], 16, 16, blk.iconFrames[1]);
						iconTex->CreateSurface(&outSlot->blockIcons[i][2], 16, 16, blk.iconFrames[2]);
						outSlot->blockAnimType[i] = 1;
					} else if (blk.iconFlag == 0x13) {
						for (SceInt32 f = 0; f < kPs1McIconFrames; ++f)
							iconTex->CreateSurface(&outSlot->blockIcons[i][f], 16, 16, blk.iconFrames[f]);
						outSlot->blockAnimType[i] = 2;
					} else {
						for (SceInt32 f = 0; f < kPs1McIconFrames; ++f)
							iconTex->CreateSurface(&outSlot->blockIcons[i][f], 16, 16, blk.iconFrames[0]);
						outSlot->blockAnimType[i] = 0;
					}

					if (blk.pocketMarker == 'M')
						outSlot->isPocketStation[i] = 1;

					ScePafMisc_AD3D3047(&sjis);
				}
			}
		}
	}

	Ps1IconTexture::Destroy();
	return ret;
}

/* 0x81028CFE */
SceInt32 Ps1McDataManager::CopyBlock(SceInt32 dstSlot, const string &blockName)
{
	SceInt32 ret = g_compatConfig.cbMcImportSlot(dstSlot, blockName.c_str());
	return ret < 0 ? ret : 0;
}

/* 0x81028D1E */
SceInt32 Ps1McDataManager::DeleteBlock(SceInt32 slotIndex, const string &blockName)
{
	Ps1McSlotData slot;
	SceInt32 ret = LoadSlotData(&slot, slotIndex);
	if (ret != 0)
		return ret;

	for (SceInt32 i = 0; i < slot.blockCount; ++i) {
		if (slot.blockNames[i][0] == blockName[0] &&
		    sce_paf_strcmp(slot.blockNames[i].c_str(), blockName.c_str()) == 0) {
			SceInt32 r = g_compatConfig.cbMcCopyBlock(slotIndex, blockName.c_str());
			return r < 0 ? r : 0;
		}
	}
	return -1;
}

/* 0x81028EAC */
SceInt32 Ps1McDataManager::IsBlockProtected(SceInt32 slotIndex, const string &blockName)
{
	Ps1McSlotData slot;
	if (LoadSlotData(&slot, slotIndex) != 0)
		return 0;

	for (SceInt32 i = 0; i < slot.blockCount; ++i) {
		if (slot.blockNames[i][0] == blockName[0] &&
		    sce_paf_strcmp(slot.blockNames[i].c_str(), blockName.c_str()) == 0) {
			return g_compatConfig.cbMcDeleteBlock(slotIndex, blockName.c_str());
		}
	}
	return 0;
}

/* 0x8102903A */
string Ps1McDataManager::GetCurrentGameId(void) const
{
	return m_currentGameId;
}
