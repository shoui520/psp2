/*
 * Sony Vita platform bindings for Gaikai Player's OpenSSL 1.0.1l build:
 * - SFMT-4253 helpers and RAND_poll() (0x81086450)
 * - Non-interactive EVP_get_pw_prompt() (0x810ccfbe) and EVP_read_pw_string_min() (0x810ccfc6)
 */
#include <arm_neon.h>
#include <scetypes.h>
#include <stddef.h>
#include <stdlib.h>

#include <openssl/evp.h>
#include <openssl/rand.h>

unsigned char cleanse_ctr = 0;
const unsigned int OPENSSL_armcap_P = 1;

#define SCE_SFMT4253_ERROR_INVALID_POINTER	((SceInt32)0x80490500)
#define SCE_SFMT4253_ERROR_INVALID_STATE	((SceInt32)0x80490501)
#define SCE_SFMT4253_ARRAY_SIZE			34
#define SCE_SFMT4253_N32			(SCE_SFMT4253_ARRAY_SIZE * 4)
#define SCE_SFMT4253_POS1			17

typedef struct SceSfmt4253Context {
	SceUInt32 idx;
	SceUInt32 sfmt[SCE_SFMT4253_ARRAY_SIZE][4];
} SceSfmt4253Context;

static const SceUInt32 s_sfmt4253Parity[4] = {
	0xa8000001U, 0xaf5390a3U, 0xb740b3f8U, 0x6c11486dU
};
static const SceUInt32 s_sfmt4253Mask[4] = {
	0x9f7bffffU, 0x9fffff5fU, 0x3efffffbU, 0xfffff7bbU
};

static inline __attribute__((always_inline)) uint32x4_t
sfmt4253Recursion(uint32x4_t a, uint32x4_t b, uint32x4_t c, uint32x4_t d, uint32x4_t mask)
{
	const uint8x16_t zero = vdupq_n_u8(0);
	uint32x4_t x;

	x = veorq_u32(a, vreinterpretq_u32_u8(vextq_u8(zero, vreinterpretq_u8_u32(a), 15)));
	x = veorq_u32(x, vandq_u32(vshrq_n_u32(b, 7), mask));
	x = veorq_u32(x, vreinterpretq_u32_u8(vextq_u8(vreinterpretq_u8_u32(c), zero, 1)));
	return veorq_u32(x, vshlq_n_u32(d, 20));
}

static __attribute__((noinline)) SceUInt32 _sceSfmt4253GenRandCore(SceSfmt4253Context *pCtx)
{
	SceUInt32 *state = &pCtx->sfmt[0][0];
	const uint32x4_t mask = vld1q_u32(s_sfmt4253Mask);
	uint32x4_t prev1, prev2, next;
	int i;

	prev1 = vld1q_u32(&state[(SCE_SFMT4253_ARRAY_SIZE - 2) * 4]);
	prev2 = vld1q_u32(&state[(SCE_SFMT4253_ARRAY_SIZE - 1) * 4]);
	for (i = 0; i < SCE_SFMT4253_ARRAY_SIZE - SCE_SFMT4253_POS1; i++) {
		next = sfmt4253Recursion(vld1q_u32(&state[i * 4]),
					 vld1q_u32(&state[(i + SCE_SFMT4253_POS1) * 4]),
					 prev1, prev2, mask);
		prev1 = prev2;
		prev2 = next;
		vst1q_u32(&state[i * 4], next);
	}
	for (; i < SCE_SFMT4253_ARRAY_SIZE; i++) {
		next = sfmt4253Recursion(vld1q_u32(&state[i * 4]),
					 vld1q_u32(&state[(i + SCE_SFMT4253_POS1 - SCE_SFMT4253_ARRAY_SIZE) * 4]),
					 prev1, prev2, mask);
		prev1 = prev2;
		prev2 = next;
		vst1q_u32(&state[i * 4], next);
	}
	pCtx->idx = 1;
	return state[0];
}

static __attribute__((noinline)) void _sceSfmt4253PeriodCertification(SceSfmt4253Context *pCtx)
{
	SceUInt32 *psfmt32 = &pCtx->sfmt[0][0];
	SceUInt32 inner = 0;
	int i, j;

	for (i = 0; i < 4; i++)
		inner ^= psfmt32[i] & s_sfmt4253Parity[i];
	for (i = 16; i > 0; i >>= 1)
		inner ^= inner >> i;
	inner &= 1;
	if (inner == 1)
		return;
	for (i = 0; i < 4; i++) {
		SceUInt32 work = 1;
		for (j = 0; j < 32; j++) {
			if ((work & s_sfmt4253Parity[i]) != 0) {
				psfmt32[i] ^= work;
				return;
			}
			work <<= 1;
		}
	}
}

__attribute__((noinline)) SceInt32 sceSfmt4253InitGenRand(SceSfmt4253Context *pCtx, SceUInt32 seed)
{
	SceUInt32 *psfmt32;
	int i;

	if (pCtx == NULL)
		return SCE_SFMT4253_ERROR_INVALID_POINTER;
	pCtx->idx = SCE_SFMT4253_N32;
	psfmt32 = &pCtx->sfmt[0][0];
	psfmt32[0] = seed;
	for (i = 1; i < SCE_SFMT4253_N32; i++)
		psfmt32[i] = 0x6c078965U * (psfmt32[i - 1] ^ (psfmt32[i - 1] >> 30)) + (SceUInt32)i;
	_sceSfmt4253PeriodCertification(pCtx);
	return 0;
}

__attribute__((noinline)) SceUInt32 sceSfmt4253GenRand32(SceSfmt4253Context *pCtx)
{
	SceUInt32 idx = pCtx->idx;

	if (idx >= SCE_SFMT4253_N32)
		return _sceSfmt4253GenRandCore(pCtx);
	pCtx->idx = idx + 1;
	return (&pCtx->sfmt[0][0])[idx];
}

__attribute__((noinline)) SceUInt64 sceSfmt4253GenRand64(SceSfmt4253Context *pCtx)
{
	SceUInt32 idx = pCtx->idx;
	const SceUInt32 *word;
	SceUInt32 high;

	if (idx >= SCE_SFMT4253_N32) {
		SceUInt32 lo = _sceSfmt4253GenRandCore(pCtx);
		pCtx->idx = 2;
		return ((SceUInt64)pCtx->sfmt[0][1] << 32) | lo;
	}
	pCtx->idx = idx + 2 - (idx & 1);
	word = &(&pCtx->sfmt[0][0])[idx];
	high = (idx & 1) == 0 ? word[1] : 0;
	return ((SceUInt64)high << 32) | word[0];
}

__attribute__((noinline)) SceInt32 _sceSfmt4253FillArrayCore(SceSfmt4253Context *pCtx, SceUInt32 *array, int size)
{
	const uint32x4_t mask = vld1q_u32(s_sfmt4253Mask);
	SceUInt32 *state, *a, *b, *out;
	uint32x4_t prev1, prev2, next;
	int i, j;

	pCtx->idx = SCE_SFMT4253_N32;
	state = &pCtx->sfmt[0][0];
	prev1 = vld1q_u32(&state[(SCE_SFMT4253_ARRAY_SIZE - 2) * 4]);
	prev2 = vld1q_u32(&state[(SCE_SFMT4253_ARRAY_SIZE - 1) * 4]);
	a = state;
	b = &state[SCE_SFMT4253_POS1 * 4];
	out = array;
	for (i = 0; i < SCE_SFMT4253_ARRAY_SIZE - SCE_SFMT4253_POS1; i++) {
		next = sfmt4253Recursion(vld1q_u32(a), vld1q_u32(b), prev1, prev2, mask);
		a += 4;
		b += 4;
		prev1 = prev2;
		prev2 = next;
		vst1q_u32(out, next);
		out += 4;
	}
	b = out - (SCE_SFMT4253_ARRAY_SIZE - SCE_SFMT4253_POS1) * 4;
	for (; i < SCE_SFMT4253_ARRAY_SIZE; i++) {
		next = sfmt4253Recursion(vld1q_u32(a), vld1q_u32(b), prev1, prev2, mask);
		a += 4;
		b += 4;
		prev1 = prev2;
		prev2 = next;
		vst1q_u32(out, next);
		out += 4;
	}
	if (i + SCE_SFMT4253_ARRAY_SIZE < size) {
		a = out - SCE_SFMT4253_ARRAY_SIZE * 4;
		b = a + SCE_SFMT4253_POS1 * 4;
		do {
			next = sfmt4253Recursion(vld1q_u32(a), vld1q_u32(b), prev1, prev2, mask);
			a += 4;
			b += 4;
			prev1 = prev2;
			prev2 = next;
			vst1q_u32(out, next);
			out += 4;
			i++;
		} while (i + SCE_SFMT4253_ARRAY_SIZE < size);
	}
	if (size < SCE_SFMT4253_ARRAY_SIZE * 2) {
		const SceUInt32 *from = &array[(size - SCE_SFMT4253_ARRAY_SIZE) * 4];

		for (j = size; j < SCE_SFMT4253_ARRAY_SIZE * 2; j++) {
			vst1q_u32(state, vld1q_u32(from));
			from += 4;
			state += 4;
		}
	}
	for (; i < size; i++) {
		next = sfmt4253Recursion(vld1q_u32(a), vld1q_u32(b), prev1, prev2, mask);
		a += 4;
		b += 4;
		prev1 = prev2;
		prev2 = next;
		vst1q_u32(out, next);
		out += 4;
		vst1q_u32(state, next);
		state += 4;
	}
	return 0;
}

__attribute__((noinline)) SceInt32 sceSfmt4253FillArray64(SceSfmt4253Context *pCtx, SceUInt64 array[], SceUInt32 size)
{
	if (pCtx == NULL || array == NULL)
		return SCE_SFMT4253_ERROR_INVALID_POINTER;
	if ((size & 1) != 0)
		return SCE_SFMT4253_ERROR_INVALID_STATE;
	if (pCtx->idx != SCE_SFMT4253_N32 || (int)(size >> 1) < SCE_SFMT4253_ARRAY_SIZE)
		return SCE_SFMT4253_ERROR_INVALID_STATE;
	return _sceSfmt4253FillArrayCore(pCtx, (SceUInt32 *)array, (int)(size >> 1));
}

__attribute__((noinline)) SceInt32 sceSfmt4253FillArray32(SceSfmt4253Context *pCtx, SceUInt32 array[], SceUInt32 size)
{
	if (pCtx == NULL || array == NULL)
		return SCE_SFMT4253_ERROR_INVALID_POINTER;
	if ((size & 3) != 0)
		return SCE_SFMT4253_ERROR_INVALID_STATE;
	return sceSfmt4253FillArray64(pCtx, (SceUInt64 *)array, size >> 1);
}

__attribute__((noinline)) SceInt32 sceSfmt4253InitByArray(SceSfmt4253Context *pCtx, const SceUInt32 initkey[], SceUInt32 keylength)
{
	SceUInt32 *state, *cur, *mid, *prev, *midLag, *end, r;
	int count, done, i, k;

	if (pCtx == NULL || initkey == NULL)
		return SCE_SFMT4253_ERROR_INVALID_POINTER;
	pCtx->idx = SCE_SFMT4253_N32;
	state = &pCtx->sfmt[0][0];
	end = state + SCE_SFMT4253_N32;
	for (cur = state; cur != end; cur++)
		*cur = 0x8b8b8b8bU;
	count = (int)keylength + 1 > SCE_SFMT4253_N32 ? (int)keylength + 1 : SCE_SFMT4253_N32;
	cur = state;
	mid = state + 64;
	prev = state + 135;
	midLag = state + 71;
	i = 0;
	done = -1;
	do {
		r = *cur ^ *mid ^ *prev;
		r = 1664525U * (r ^ (r >> 27));
		*mid += r;
		if (initkey != NULL) {
			if (i == 0) {
				r += keylength;
			} else {
				r += *initkey++;
				if (done + 1 == (int)keylength)
					initkey = NULL;
			}
		}
		r += (SceUInt32)i;
		*cur = r;
		*midLag += r;
		i++;
		done++;
		cur++;
		mid++;
		prev++;
		midLag++;
		if (i >= SCE_SFMT4253_N32)
			i = 0;
		if (cur == end)
			cur = state;
		if (mid == end)
			mid = state;
		if (prev == end)
			prev = state;
		if (midLag == end)
			midLag = state;
	} while (done != count - 1);
	for (k = SCE_SFMT4253_N32; k != 0; k--) {
		r = *cur + *mid + *prev;
		r = 1566083941U * (r ^ (r >> 27));
		*mid ^= r;
		r -= (SceUInt32)i;
		*cur = r;
		*midLag ^= r;
		i++;
		cur++;
		mid++;
		prev++;
		midLag++;
		if (i >= SCE_SFMT4253_N32)
			i = 0;
		if (cur == end)
			cur = state;
		if (mid == end)
			mid = state;
		if (prev == end)
			prev = state;
		if (midLag == end)
			midLag = state;
	}
	_sceSfmt4253PeriodCertification(pCtx);
	return 0;
}

int RAND_poll(void)
{
	SceSfmt4253Context ctx;
	unsigned char buf[32];
	SceUInt32 val = 0;
	unsigned int i;

	ctx.idx = (SceUInt32)rand();
	sceSfmt4253InitGenRand(&ctx, (SceUInt32)rand());
	for (i = 0; i < sizeof(buf); i++) {
		if ((i & 3) == 0)
			val = sceSfmt4253GenRand32(&ctx);
		buf[i] = (unsigned char)val;
		val >>= 8;
	}
	RAND_add(buf, (int)sizeof(buf), 0.0);
	return 1;
}

void EVP_set_pw_prompt(const char *prompt)
{
	(void)prompt;
}

char *EVP_get_pw_prompt(void)
{
	return NULL;
}

int EVP_read_pw_string(char *buf, int len, const char *prompt, int verify)
{
	(void)buf;
	(void)len;
	(void)prompt;
	(void)verify;
	return 0;
}

int EVP_read_pw_string_min(char *buf, int min, int len, const char *prompt, int verify)
{
	(void)buf;
	(void)min;
	(void)len;
	(void)prompt;
	(void)verify;
	return 0;
}

int EVP_BytesToKey(const EVP_CIPHER *type, const EVP_MD *md, const unsigned char *salt,
		   const unsigned char *data, int datal, int count,
		   unsigned char *key, unsigned char *iv)
{
	(void)type;
	(void)md;
	(void)salt;
	(void)data;
	(void)datal;
	(void)count;
	(void)key;
	(void)iv;
	return 0;
}
