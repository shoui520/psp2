/*
 * musiccore_util.h: slot ID packing and internal audio codec module helpers
 * for musiccore_plugin (3.650.011-CEX: 0x811D3588..0x811D35EF).
 */
#ifndef MUSICCORE_UTIL_H
#define MUSICCORE_UTIL_H

#include <stdint.h>

uint8_t musicCoreMakeSlotId(uint8_t category, uint8_t index);
uint8_t musicCoreSlotCategory(uint8_t slotId);
uint8_t musicCoreSlotIndex(uint8_t slotId);
int musicCoreLoadAudioCodec();
int musicCoreUnloadAudioCodec();
bool musicCoreIsAudioCodecLoaded();

#endif /* MUSICCORE_UTIL_H */
