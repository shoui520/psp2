#include <stdint.h>
#include "ces_jis_profile.h"

uint8_t _sceCesJisX0213Plane2RowGetSJisRow(uint8_t ku)
{
	if (ku >= 0x4e) {
		if (ku <= 0x5e)
			return (uint8_t)(ku + 26);
		return 0;
	}
	if (ku >= 0x0c && ku <= 0x0f)
		return (uint8_t)(ku + 88);
	switch (ku) {
	case 0:
	case 2:
		return 0;
	case 8:
		ku = 2;
		return (uint8_t)(ku + 94);
	default:
		break;
	}
	if (ku <= 5)
		return (uint8_t)(ku + 94);
	return 0;
}
