#include "pub_crt.h"

bool PubIsSameName(const char *left, const char *right)
{
	int length = PubStrlen(left);

	if (length != PubStrlen(right))
		return false;
	for (int i = 0; i < length; i++) {
		if (left[i] == right[i])
			continue;
		if (left[i] >= 'A' && left[i] <= 'Z' && left[i] + 0x20 == right[i])
			continue;
		if (right[i] >= 'A' && right[i] <= 'Z' && right[i] + 0x20 == left[i])
			continue;
		return false;
	}
	return true;
}
