#include <sys/types.h>

/*
 * The number of bits set in `x' (nothing in NBL calls it).
 */
int
popcount(x)
	u_int x;
{
	int n = 0;

	while (x != 0) {
		n += x & 1;
		x >>= 1;
	}
	return (n);
}
