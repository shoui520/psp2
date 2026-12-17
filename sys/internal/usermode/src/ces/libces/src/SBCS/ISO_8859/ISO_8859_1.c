#include <stddef.h>
#include <stdint.h>
#include "../ces_sbcs_profile.h"

static const SceCesSbcsUcsProfile cesSbcsUcsProfile_ISO8859_1 = {
	0x06410000,
	0,
	(_sceCesMbcsToUcs4Func *)sceCesSbcsToUcs4,
	(_sceCesUcs4ToMbcsFunc *)sceCesUcs4ToSbcs,
	NULL,
};

const SceCesSbcsUcsProfile *sceCesRefersUcsProfileIso8859_1(void)
{
	return &cesSbcsUcsProfile_ISO8859_1;
}
