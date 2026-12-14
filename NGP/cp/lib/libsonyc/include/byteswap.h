/*
 * libsonyc: <byteswap.h>, bswap_16(), bswap_32() and bswap_64() as Linux's C library has
 * them: expressions, not calls.
 */
#ifndef _BYTESWAP_H_
#define _BYTESWAP_H_

#define bswap_16(x)	((unsigned short)((((x) >> 8) & 0xff) | (((x) & 0xff) << 8)))
#define bswap_32(x)	((((x) & 0xff000000u) >> 24) | (((x) & 0x00ff0000u) >> 8) | \
			 (((x) & 0x0000ff00u) << 8) | (((x) & 0x000000ffu) << 24))
#define bswap_64(x)	((((x) & 0xff00000000000000ull) >> 56) | \
			 (((x) & 0x00ff000000000000ull) >> 40) | \
			 (((x) & 0x0000ff0000000000ull) >> 24) | \
			 (((x) & 0x000000ff00000000ull) >> 8) | \
			 (((x) & 0x00000000ff000000ull) << 8) | \
			 (((x) & 0x0000000000ff0000ull) << 24) | \
			 (((x) & 0x000000000000ff00ull) << 40) | \
			 (((x) & 0x00000000000000ffull) << 56))

#endif /* _BYTESWAP_H_ */
