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

/* 0x811F2C18 */
void musicCoreClampPlayRange(uint32_t startReq, uint32_t endReq, uint32_t posReq,
			     uint32_t duration, int speed,
			     uint32_t *ioStart, uint32_t *ioEnd, uint32_t *ioPos)
{
	if (startReq == 0xFFFFFFFEu) {
		uint32_t cur = *ioStart;
		if (cur == 0xFFFFFFFFu || cur == 0xFFFFFFFEu || cur == 0xFFFFFFFCu)
			*ioStart = 0u;
		else if (cur == 0xFFFFFFFDu)
			*ioStart = duration;
	} else if (startReq == 0xFFFFFFFFu) {
		*ioStart = 0xFFFFFFFFu;
	} else if (startReq == 0xFFFFFFFCu) {
		*ioStart = 0u;
	} else if (startReq == 0xFFFFFFFDu) {
		*ioStart = duration;
	} else {
		*ioStart = (startReq > duration) ? duration : startReq;
	}

	uint32_t endVal;
	if (endReq == 0xFFFFFFFEu) {
		endVal = *ioEnd;
		if (endVal == 0xFFFFFFFCu) {
			endVal = 0u;
			*ioEnd = 0u;
		} else if (endVal == 0xFFFFFFFFu || endVal == 0xFFFFFFFEu || endVal == 0xFFFFFFFDu) {
			endVal = duration;
			*ioEnd = duration;
		}
	} else if (endReq == 0xFFFFFFFFu) {
		endVal = 0xFFFFFFFFu;
		*ioEnd = 0xFFFFFFFFu;
	} else if (endReq == 0xFFFFFFFCu) {
		endVal = 0u;
		*ioEnd = 0u;
	} else if (endReq == 0xFFFFFFFDu) {
		endVal = duration;
		*ioEnd = duration;
	} else {
		endVal = (endReq > duration) ? duration : endReq;
		*ioEnd = endVal;
	}

	uint32_t startVal = *ioStart;
	if (startVal != 0xFFFFFFFFu && endVal != 0xFFFFFFFFu && startVal > endVal) {
		*ioEnd = startVal;
		endVal = startVal;
	}

	uint32_t posVal;
	if (posReq == 0xFFFFFFFEu) {
		posVal = *ioPos;
		if (posVal == 0xFFFFFFFCu) {
			posVal = 0u;
			*ioPos = 0u;
		} else if (posVal == 0xFFFFFFFFu || posVal == 0xFFFFFFFEu) {
			if (speed < 0) {
				posVal = endVal;
				*ioPos = endVal;
			} else {
				posVal = *ioStart;
				*ioPos = posVal;
			}
		} else if (posVal == 0xFFFFFFFDu) {
			posVal = duration;
			*ioPos = duration;
		}
	} else if (posReq == 0xFFFFFFFFu) {
		if (speed < 0) {
			posVal = (endVal == 0xFFFFFFFFu) ? duration : endVal;
			*ioPos = posVal;
		} else {
			posVal = *ioStart;
			if (posVal == 0xFFFFFFFFu) {
				posVal = 0u;
				*ioPos = 0u;
			} else {
				*ioPos = posVal;
			}
		}
	} else if (posReq == 0xFFFFFFFCu) {
		posVal = 0u;
		*ioPos = 0u;
	} else if (posReq == 0xFFFFFFFDu) {
		posVal = duration;
		*ioPos = duration;
	} else {
		posVal = posReq;
		*ioPos = posReq;
	}

	if (posVal == 0xFFFFFFFFu)
		return;

	if (speed < 0) {
		uint32_t curEnd = *ioEnd;
		if (curEnd != 0xFFFFFFFFu && posVal > curEnd) {
			posVal = curEnd;
			*ioPos = curEnd;
		}
	} else {
		uint32_t curStart = *ioStart;
		if (curStart != 0xFFFFFFFFu && posVal < curStart) {
			posVal = curStart;
			*ioPos = curStart;
		}
	}

	if (posReq != 0xFFFFFFFEu && posVal + 100u > duration) {
		*ioPos = (duration > 100u) ? (duration - 100u) : 0u;
	}
}
