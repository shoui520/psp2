/*
 * Thin SceVshBridge user-side stub wrappers for calendar_review_dialog
 * (0x810fb060 vshRtcSetCurrentTick, 0x810fb068 vshAppMgrSystemParamDateTimeSetConf).
 */
#include <scetypes.h>

int _vshRtcSetCurrentTick(const void *tick);
int _vshAppMgrSystemParamDateTimeSetConf(const void *conf);

int vshRtcSetCurrentTick(const void *tick)
{
	return _vshRtcSetCurrentTick(tick);
}

int vshAppMgrSystemParamDateTimeSetConf(const void *conf)
{
	return _vshAppMgrSystemParamDateTimeSetConf(conf);
}
