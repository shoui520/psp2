/*
 * SceCompatDialogPlugin (vs0:sys/external/libcdlg_compat.suprx):
 * PocketStation status/launch/resume bridge (0x81026062..0x81026292).
 */
#ifndef COMPAT_POCKETSTATION_H
#define COMPAT_POCKETSTATION_H

#include <scetypes.h>

SceInt32 CompatPocketStationInit(void);
SceInt32 CompatPocketStationTerm(void);
SceBool CompatPocketStationIsInstalled(void);
SceBool CompatPocketStationIsEnabled(void);
SceBool CompatPocketStationIsAvailable(void);
SceBool CompatPocketStationHasData(void);
void CompatPocketStationSetDispMode(SceBool enable);
SceInt32 CompatPocketStationGetSlot(void);
SceBool CompatPocketStationIsSlot(SceInt32 slot);
SceInt32 CompatPocketStationLaunch(void);
SceInt32 CompatPocketStationOnResume(void);

#endif /* COMPAT_POCKETSTATION_H */
