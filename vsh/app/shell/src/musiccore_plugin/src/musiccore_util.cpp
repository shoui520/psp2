/*
 * musiccore_util.cpp: slot ID packing and internal audio codec module helpers
 * for musiccore_plugin (3.650.011-CEX: 0x811D3588..0x811D35EF).
 */
#include "musiccore_util.h"
#include <kernel/sysmodule.h>

#define MUSICCORE_UTIL_ERR_FAIL ((int)0x8FFF0002u)

/* 0x811D3588 */
uint8_t musicCoreMakeSlotId(uint8_t category, uint8_t index)
{
	return static_cast<uint8_t>((category & 0xFu) | ((index & 0xFu) << 4));
}

/* 0x811D3592 */
uint8_t musicCoreSlotCategory(uint8_t slotId)
{
	return static_cast<uint8_t>(slotId & 0xFu);
}

/* 0x811D3598 */
uint8_t musicCoreSlotIndex(uint8_t slotId)
{
	return static_cast<uint8_t>(slotId >> 4);
}

/* 0x811D359E */
int musicCoreLoadAudioCodec()
{
	if (sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_AUDIOCODEC) < 0)
		return MUSICCORE_UTIL_ERR_FAIL;
	return 0;
}

/* 0x811D35BA */
int musicCoreUnloadAudioCodec()
{
	if (sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_AUDIOCODEC) < 0)
		return MUSICCORE_UTIL_ERR_FAIL;
	return 0;
}

/* 0x811D35D6 */
bool musicCoreIsAudioCodecLoaded()
{
	return sceSysmoduleIsLoadedInternal(SCE_SYSMODULE_INTERNAL_AUDIOCODEC) == 0;
}
