/*
 * SceCompatDialogPlugin: PocketStation status/launch/resume bridge
 * (0x81026062..0x81026292).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "compat_dialog_plugin.h"
#include "compat_menu_root.h"
#include "compat_pocketstation.h"
#include "ps1mc_menu.h"

using namespace paf;

static PocketStationInfo *s_pocsInfo = NULL;
static string s_pocsEmptyStr("");

/* 0x81026062 */
SceInt32 CompatPocketStationInit(void)
{
	if (s_pocsInfo == NULL)
		s_pocsInfo = new PocketStationInfo;
	return 0;
}

/* 0x81026084 */
SceInt32 CompatPocketStationTerm(void)
{
	if (s_pocsInfo != NULL) {
		delete s_pocsInfo;
		s_pocsInfo = NULL;
	}
	return 0;
}

/* 0x810260A6 */
SceBool CompatPocketStationIsInstalled(void)
{
	if (s_pocsInfo == NULL)
		return SCE_FALSE;
	if (g_compatConfig.cbPocsGetInfo(s_pocsInfo) >= 0)
		return s_pocsInfo->isInstalled != 0;
	s_pocsInfo->isInstalled = 0;
	s_pocsInfo->isEnabled = 0;
	s_pocsInfo->slotIndex = 0;
	return SCE_FALSE;
}

/* 0x810260DC */
SceBool CompatPocketStationIsEnabled(void)
{
	if (s_pocsInfo == NULL)
		return SCE_FALSE;
	if (g_compatConfig.cbPocsGetInfo(s_pocsInfo) >= 0)
		return s_pocsInfo->isEnabled != 0;
	s_pocsInfo->isInstalled = 0;
	s_pocsInfo->isEnabled = 0;
	s_pocsInfo->slotIndex = 0;
	return SCE_FALSE;
}

/* 0x81026112 */
SceBool CompatPocketStationIsAvailable(void)
{
	if (s_pocsInfo == NULL)
		return SCE_FALSE;
	if (g_compatConfig.cbPocsGetInfo(s_pocsInfo) >= 0) {
		if (s_pocsInfo->isEnabled != 0)
			return s_pocsInfo->isInstalled != 0;
		return SCE_FALSE;
	}
	s_pocsInfo->isInstalled = 0;
	s_pocsInfo->isEnabled = 0;
	s_pocsInfo->slotIndex = 0;
	return SCE_FALSE;
}

/* 0x8102614E */
SceBool CompatPocketStationHasData(void)
{
	if (s_pocsInfo == NULL)
		return SCE_FALSE;
	SceInt32 ret = g_compatConfig.cbPocsGetInfo(s_pocsInfo);
	SceUInt8 hasData = s_pocsInfo->hasData;
	if (ret < 0) {
		s_pocsInfo->isInstalled = 0;
		s_pocsInfo->isEnabled = 0;
		s_pocsInfo->slotIndex = 0;
	}
	return hasData > 0 ? SCE_TRUE : SCE_FALSE;
}

/* 0x81026182 */
void CompatPocketStationSetDispMode(SceBool enable)
{
	if (g_compatConfig.cbPocsSetDispMode != NULL)
		g_compatConfig.cbPocsSetDispMode(enable != SCE_FALSE ? SCE_TRUE : SCE_FALSE);
}

/* 0x8102619C */
SceInt32 CompatPocketStationGetSlot(void)
{
	if (s_pocsInfo == NULL)
		return 0;
	SceInt32 ret = g_compatConfig.cbPocsGetInfo(s_pocsInfo);
	SceUInt8 slot = s_pocsInfo->slotIndex;
	if (ret < 0) {
		s_pocsInfo->isInstalled = 0;
		s_pocsInfo->isEnabled = 0;
		s_pocsInfo->slotIndex = 0;
		slot = 0;
	}
	return static_cast<SceInt32>(slot);
}

/* 0x810261CE */
SceBool CompatPocketStationIsSlot(SceInt32 slot)
{
	if (s_pocsInfo == NULL)
		return SCE_FALSE;
	SceInt32 ret = g_compatConfig.cbPocsGetInfo(s_pocsInfo);
	SceUInt8 curSlot = s_pocsInfo->slotIndex;
	if (ret < 0) {
		s_pocsInfo->isInstalled = 0;
		s_pocsInfo->isEnabled = 0;
		s_pocsInfo->slotIndex = 0;
		curSlot = 0;
	}
	return (curSlot == static_cast<SceUInt8>(slot)) ? SCE_TRUE : SCE_FALSE;
}

/* 0x8102620C */
SceInt32 CompatPocketStationLaunch(void)
{
	if (s_pocsInfo != NULL)
		return g_compatConfig.cbPocsLaunch();
	return 0;
}

/* 0x81026234 */
SceInt32 CompatPocketStationOnResume(void)
{
	Ps1McMenuOnResume();
	return 0;
}
