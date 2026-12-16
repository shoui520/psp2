#include "wps_spi.h"
#include <rtc.h>

extern "C" SceUInt64 sceLocationGetAccumulativeTime(void);

namespace WPS {
namespace SPI {

/* 0x8103a52c */
__attribute__((noinline))
bool convertDateTimeToMs(const SceDateTime *dt, uint64_t *outMs)
{
	int microsecond = (dt != NULL) ? (int)dt->microsecond : (int)0x80251001;
	SceUInt64 epochSec;
	if (microsecond < 0 || microsecond > 999999)
		return false;
	if (sceRtcGetTime64_t(dt, &epochSec) < 0)
		return false;
	*outMs = epochSec * 1000ULL + (uint64_t)(microsecond / 1000);
	return true;
}

/* 0x8100f9b4 */
unsigned long getTickCountMs()
{
	return (unsigned long)(sceLocationGetAccumulativeTime() / 1000ULL);
}

/* 0x8100f9c6 */
void getCurrentUtcTimeMs(uint64_t *outMs)
{
	SceDateTime dt;
	sceRtcGetCurrentClock(&dt, 0);
	*outMs = 0;
	convertDateTimeToMs(&dt, outMs);
}

} /* namespace SPI */
} /* namespace WPS */
