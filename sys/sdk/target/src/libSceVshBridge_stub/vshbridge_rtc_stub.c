/*
 * The user side of SceVshBridge's RTC secure-tick call, as the stub library links it into
 * a module (the file's name ours).
 */
#include <scetypes.h>

int _vshRtcGetCurrentSecureTick(void *tick);

int vshRtcGetCurrentSecureTick(void *tick)
{
	return _vshRtcGetCurrentSecureTick(tick);
}
