/* The encryption of DOCUMENT.DAT: DES in CBC mode, a hash behind each part. */
#include <stdint.h>
#include <std/string.h>
#include "psp_document.h"

extern "C" {
int sceDesSetKey(uint32_t *schedule, uint64_t key);
uint64_t sceDesDecryptBlock(const uint32_t *schedule, uint64_t block);

int sceSha1Digest(const void *data, uint32_t size, void *digest);
int sceSha1BlockInit(void *context);
int sceSha1BlockUpdate(void *context, const void *data, uint32_t size);
int sceSha1BlockResult(void *context, void *digest);
}

#define DES_BLOCK_SIZE		8
#define SHA1_BLOCK_SIZE		64
#define SHA1_DIGEST_SIZE	20
#define DOCUMENT_HASH_SIZE	16

/* the pads of the keyed hash; the outer one is its result over the inner */
#define HMAC_INNER_PAD		0x36
#define HMAC_OUTER_PAD		0x5C

union DesBlock {
	uint64_t value;
	uint32_t words[2];
	uint8_t bytes[DES_BLOCK_SIZE];
};

/* a key's schedule and the encrypted block before the one decrypted */
struct DesCbcContext {
	uint32_t schedule[32];
	uint8_t vector[DES_BLOCK_SIZE];
};

struct Sha1Context {
	uint32_t state[5];
	uint16_t rest;
	uint16_t done;
	uint64_t size;
	uint8_t block[SHA1_BLOCK_SIZE];
	uint8_t digest[SHA1_DIGEST_SIZE];
};

static const uint8_t s_pspHashKey[DOCUMENT_HASH_SIZE] = {
	0x4D, 0x1B, 0x6B, 0x12, 0x69, 0xDD, 0xD2, 0x2F,
	0xAA, 0xE1, 0xF5, 0x42, 0x07, 0xE7, 0x98, 0xB5
};

static DesBlock s_psoneKey = { 0x39F7EFA16CCE5F4CULL };
static DesBlock s_pspKey = { 0xDA3923EF9C61B930ULL };
static DesBlock s_psoneBlock;
static DesCbcContext s_psoneContext;
static DesBlock s_pspBlock;
static DesCbcContext s_pspContext;

static inline void CopyBlock(uint8_t *to, const uint8_t *from)
{
	for (int i = 0; i < DES_BLOCK_SIZE; i++)
		to[i] = from[i];
}

/* a block's bytes in the order of the 64-bit value DES works on */
static inline void ReverseBlock(uint8_t *to, const uint8_t *from)
{
	to += DES_BLOCK_SIZE - 1;
	for (int i = 0; i < DES_BLOCK_SIZE; i++)
		*to-- = *from++;
}

int PsoneDocumentCheckHash(const void *data, const void *hash, uint32_t size)
{
	uint8_t digest[SHA1_DIGEST_SIZE];

	sceSha1Digest(data, size, digest);
	return sce_paf_memcmp(hash, digest, DOCUMENT_HASH_SIZE);
}

/* a part of a PlayStation title's document, in place */
int PsoneDocumentDecrypt(void *data, uint32_t size)
{
	uint8_t *block = static_cast<uint8_t *>(data);
	uint32_t num = size / DES_BLOCK_SIZE;
	DesBlock first;
	DesBlock work;
	int ret = 0;

	first.value = 0x0BE354E1F5C419A8ULL;
	if (sceDesSetKey(s_psoneContext.schedule, s_psoneKey.value) >= 0)
		CopyBlock(s_psoneContext.vector, first.bytes);
	for (uint32_t i = 0; i < num; i++) {
		ReverseBlock(work.bytes, block);
		work.value = sceDesDecryptBlock(s_psoneContext.schedule, work.value);
		for (int j = 0; j < DES_BLOCK_SIZE; j++) {
			s_psoneBlock.bytes[j] = s_psoneContext.vector[j] ^ work.bytes[DES_BLOCK_SIZE - 1 - j];
			s_psoneContext.vector[j] = block[j];
		}
		*reinterpret_cast<DesBlock *>(block) = s_psoneBlock;
		block += DES_BLOCK_SIZE;
	}
	return ret;
}

void PsoneDocumentInitKey(void)
{
	s_psoneKey.value = 0x39F7EFA16CCE5F4CULL;
}

int PspDocumentCheckHash(const void *data, const void *hash, uint32_t size)
{
	uint8_t digest[SHA1_DIGEST_SIZE];
	Sha1Context context;
	uint8_t pad[SHA1_BLOCK_SIZE];
	uint8_t inner[SHA1_DIGEST_SIZE];

	sce_paf_memset(pad, 0, sizeof(pad));
	sce_paf_memcpy(pad, s_pspHashKey, sizeof(s_pspHashKey));
	for (int i = 0; i < SHA1_BLOCK_SIZE; i++)
		pad[i] ^= HMAC_INNER_PAD;
	sceSha1BlockInit(&context);
	sceSha1BlockUpdate(&context, pad, sizeof(pad));
	sceSha1BlockUpdate(&context, data, size);
	sceSha1BlockResult(&context, inner);
	for (int i = 0; i < SHA1_BLOCK_SIZE; i++)
		pad[i] ^= HMAC_INNER_PAD ^ HMAC_OUTER_PAD;
	sceSha1BlockInit(&context);
	sceSha1BlockUpdate(&context, pad, sizeof(pad));
	sceSha1BlockUpdate(&context, inner, sizeof(inner));
	sceSha1BlockResult(&context, digest);
	return sce_paf_memcmp(hash, digest, DOCUMENT_HASH_SIZE);
}

/* a part of a PSP title's document, in place */
int PspDocumentDecrypt(void *data, uint32_t size)
{
	uint8_t *block = static_cast<uint8_t *>(data);
	uint32_t num = size / DES_BLOCK_SIZE;
	DesBlock first;
	DesBlock work;
	int ret = 0;

	first.value = 0xD91291965089EE2DULL;
	if (sceDesSetKey(s_pspContext.schedule, s_pspKey.value) >= 0)
		CopyBlock(s_pspContext.vector, first.bytes);
	for (uint32_t i = 0; i < num; i++) {
		ReverseBlock(work.bytes, block);
		work.value = sceDesDecryptBlock(s_pspContext.schedule, work.value);
		for (int j = 0; j < DES_BLOCK_SIZE; j++) {
			s_pspBlock.bytes[j] = s_pspContext.vector[j] ^ work.bytes[DES_BLOCK_SIZE - 1 - j];
			s_pspContext.vector[j] = block[j];
		}
		*reinterpret_cast<DesBlock *>(block) = s_pspBlock;
		block += DES_BLOCK_SIZE;
	}
	return ret;
}

/* the document's own key from the one its license gives, whose halves are big-endian */
int PspDocumentSetKey(const void *key, uint32_t size)
{
	const uint32_t *words = static_cast<const uint32_t *>(key);
	uint32_t low = words[1];
	uint32_t high = words[0];
	uint32_t swapped[2];

	swapped[0] = ((low >> 8) & 0xFF00) | (low >> 24) | ((low << 8) & 0xFF0000) | (low << 24);
	swapped[1] = ((high >> 8) & 0xFF00) | (high >> 24) | ((high << 8) & 0xFF0000) | (high << 24);
	sce_paf_memcpy(&s_pspKey, swapped, sizeof(s_pspKey));
	s_pspKey.value ^= 0xF932FF26474A8DC0ULL;
	return 0;
}

void PspDocumentInitKey(void)
{
	s_pspKey.value = 0xDA3923EF9C61B930ULL;
}
