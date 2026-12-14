/*
 * platform.c - the platform's TLP information: gathered from where the platform keeps it
 * scattered (platform_get_scattered_tlp_info(), the platform's own file), and erased
 */
#include <string.h>

#include "platform.h"

/* gather the TLP information: bit n of its byte i is bit 0 of scattered byte i * 8 + n */
int platform_get_tlp_info(struct platform_tlp_info *info)
{
	const unsigned char *scattered = platform_get_scattered_tlp_info();
	unsigned char *bytes = (unsigned char *)info;
	int i, bit;

	for (i = 0; i != sizeof(*info); i++) {
		for (bit = 0; bit != 8; bit++) {
			bytes[i] &= ~(1 << bit);
			bytes[i] |= (scattered[i * 8 + bit] & 1) << bit;
		}
	}
	return 0;
}

void platform_terminate_tlp_info(void)
{
	memset(platform_get_scattered_tlp_info(), 0, PLATFORM_SCATTERED_TLP_INFO_SIZE);
}

void platform_cleanse_tlp_info(struct platform_tlp_info *info)
{
	memset(info, 0, sizeof(*info));
}
