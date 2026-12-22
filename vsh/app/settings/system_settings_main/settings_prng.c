/*
 * FIPS 186-2 SHA-1 PRNG helper & callback registry (0x8116a4f8..0x8116ad4c).
 * Used by SceSettings PRNG init in main.cpp and Wi-Fi WPS/AOSS crypto.
 */
#include <stdint.h>

typedef int (*SettingsPrngCallback)(unsigned char *buf, int len);

typedef struct SettingsSha1State {
	uint32_t h[5];
	uint32_t count[2];
	uint32_t unused;
} SettingsSha1State;

static int settingsPrngDefaultCallback(unsigned char *buf, int len)
{
	(void)buf;
	(void)len;
	return 0;
}

static SettingsPrngCallback s_prngCallback = settingsPrngDefaultCallback;

int settingsPrngHasCallback(void)
{
	return s_prngCallback != settingsPrngDefaultCallback;
}

int settingsPrngInvokeCallback(unsigned char *buf, int len)
{
	if (s_prngCallback != settingsPrngDefaultCallback)
		return s_prngCallback(buf, len);
	return 0;
}

int settingsPrngSetCallback(SettingsPrngCallback cb)
{
	s_prngCallback = cb;
	return 0;
}

static inline uint32_t rotl32(uint32_t x, unsigned int n)
{
	return (x << n) | (x >> (32u - n));
}

static int sha1Transform(SettingsSha1State *state, const unsigned char block[64])
{
	uint32_t w[80];
	uint32_t a, b, c, d, e;
	int i;

	for (i = 0; i < 16; i++) {
		w[i] = ((uint32_t)block[i * 4 + 0] << 24) |
		       ((uint32_t)block[i * 4 + 1] << 16) |
		       ((uint32_t)block[i * 4 + 2] << 8) |
		       (uint32_t)block[i * 4 + 3];
	}
	for (i = 16; i < 80; i++) {
		uint32_t v = w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16];
		w[i] = rotl32(v, 1);
	}

	a = state->h[0];
	b = state->h[1];
	c = state->h[2];
	d = state->h[3];
	e = state->h[4];

	for (i = 0; i < 80; i++) {
		uint32_t f, k, tmp;
		if (i < 20) {
			f = (b & (c ^ d)) ^ d;
			k = 0x5A827999u;
		} else if (i < 40) {
			f = b ^ c ^ d;
			k = 0x6ED9EBA1u;
		} else if (i < 60) {
			f = (b & c) | (d & (b | c));
			k = 0x8F1BBCDCu;
		} else {
			f = b ^ c ^ d;
			k = 0xCA62C1D6u;
		}
		tmp = rotl32(a, 5) + f + e + k + w[i];
		e = d;
		d = c;
		c = rotl32(b, 30);
		b = a;
		a = tmp;
	}

	state->h[0] += a;
	state->h[1] += b;
	state->h[2] += c;
	state->h[3] += d;
	state->h[4] += e;
	return 0;
}

static void add160(const uint32_t a[5], const uint32_t b[5], uint32_t out[5])
{
	uint32_t carry = 0;
	int i;

	for (i = 4; i >= 0; i--) {
		uint32_t maxVal = a[i] > b[i] ? a[i] : b[i];
		uint32_t sum = a[i] + b[i] + carry;
		out[i] = sum;
		if (sum < maxVal || (a[i] == 0xFFFFFFFFu && b[i] == 0xFFFFFFFFu))
			carry = 1;
		else
			carry = 0;
	}
}

int settingsPrngFips186Step(unsigned char out[20], unsigned char xkey[20],
			    const unsigned char xseed[20])
{
	uint32_t keyWords[5];
	uint32_t seedWords[5];
	uint32_t sumWords[5];
	unsigned char block[64];
	SettingsSha1State sha;
	int i;

	for (i = 0; i < 5; i++) {
		keyWords[i] = ((uint32_t)xkey[i * 4 + 0] << 24) |
			      ((uint32_t)xkey[i * 4 + 1] << 16) |
			      ((uint32_t)xkey[i * 4 + 2] << 8) |
			      (uint32_t)xkey[i * 4 + 3];
		seedWords[i] = ((uint32_t)xseed[i * 4 + 0] << 24) |
			       ((uint32_t)xseed[i * 4 + 1] << 16) |
			       ((uint32_t)xseed[i * 4 + 2] << 8) |
			       (uint32_t)xseed[i * 4 + 3];
	}

	add160(keyWords, seedWords, sumWords);

	for (i = 0; i < 5; i++) {
		block[i * 4 + 0] = (unsigned char)(sumWords[i] >> 24);
		block[i * 4 + 1] = (unsigned char)(sumWords[i] >> 16);
		block[i * 4 + 2] = (unsigned char)(sumWords[i] >> 8);
		block[i * 4 + 3] = (unsigned char)(sumWords[i]);
	}
	for (i = 20; i < 64; i++)
		block[i] = 0;

	sha.h[0] = 0x67452301u;
	sha.h[1] = 0xEFCDAB89u;
	sha.h[2] = 0x98BADCFEu;
	sha.h[3] = 0x10325476u;
	sha.h[4] = 0xC3D2E1F0u;
	sha.count[0] = 0;
	sha.count[1] = 0;
	sha.unused = 0;

	sha1Transform(&sha, block);

	for (i = 0; i < 5; i++) {
		seedWords[i] = sha.h[i];
		out[i * 4 + 0] = (unsigned char)(sha.h[i] >> 24);
		out[i * 4 + 1] = (unsigned char)(sha.h[i] >> 16);
		out[i * 4 + 2] = (unsigned char)(sha.h[i] >> 8);
		out[i * 4 + 3] = (unsigned char)(sha.h[i]);
	}

	add160(keyWords, seedWords, sumWords);
	seedWords[0] = 0;
	seedWords[1] = 0;
	seedWords[2] = 0;
	seedWords[3] = 0;
	seedWords[4] = 1;
	add160(sumWords, seedWords, keyWords);

	for (i = 0; i < 5; i++) {
		xkey[i * 4 + 0] = (unsigned char)(keyWords[i] >> 24);
		xkey[i * 4 + 1] = (unsigned char)(keyWords[i] >> 16);
		xkey[i * 4 + 2] = (unsigned char)(keyWords[i] >> 8);
		xkey[i * 4 + 3] = (unsigned char)(keyWords[i]);
	}

	return 0;
}
