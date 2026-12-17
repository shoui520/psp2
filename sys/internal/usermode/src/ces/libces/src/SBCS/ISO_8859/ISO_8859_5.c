#include <stddef.h>
#include <stdint.h>
#include "../ces_sbcs_profile.h"

static uint32_t cesIso8859_5_getUCS(const SceCesSbcs *iso8859, uint8_t scb)
{
	(void)iso8859;
	if (scb < 0xa0)
		return 0;
	switch (scb) {
	case 0xa0:
		return 0x00a0;
	case 0xad:
		return 0x00ad;
	case 0xf0:
		return 0x2116;
	case 0xfd:
		return 0x00a7;
	default:
		return (uint32_t)scb + 0x360;
	}
}

static uint8_t cesIso8859_5_getSBC(const SceCesSbcs *iso8859, uint32_t ucs)
{
	(void)iso8859;
	if (ucs >= 0x401 && ucs <= 0x45f) {
		uint8_t sbc = (uint8_t)(ucs - 0x360);
		switch (sbc) {
		case 0xa0:
		case 0xad:
		case 0xf0:
		case 0xfd:
			return 0;
		default:
			return sbc;
		}
	}
	switch (ucs) {
	case 0x00a0:
		return 0xa0;
	case 0x00ad:
		return 0xad;
	case 0x2116:
		return 0xf0;
	case 0x00a7:
		return 0xfd;
	default:
		return 0;
	}
}

static const SceCesSbcs cesISO8859_5 = {
	cesIso8859_5_getUCS,
	cesIso8859_5_getSBC,
	0x00a0,
	0,
};

static const SceCesSbcsUcsProfile cesSbcsUcsProfile_ISO8859_5 = {
	0x064c0000,
	0,
	(_sceCesMbcsToUcs4Func *)sceCesSbcsToUcs4,
	(_sceCesUcs4ToMbcsFunc *)sceCesUcs4ToSbcs,
	&cesISO8859_5,
};

const SceCesSbcsUcsProfile *sceCesRefersUcsProfileIso8859_5(void)
{
	return &cesSbcsUcsProfile_ISO8859_5;
}
