/*
 * IDU settings plugin — id.dat helper functions (0x81051e40..0x8105229c CEX).
 */
#ifndef IDU_SETTINGS_PLUGIN_IDU_ID_DAT_H
#define IDU_SETTINGS_PLUGIN_IDU_ID_DAT_H

#include <scetypes.h>

int iduCreateIdDat(SceUInt32 svr);
bool iduCheckIdDat(SceUInt32 expectedSvr);

#endif /* IDU_SETTINGS_PLUGIN_IDU_ID_DAT_H */
