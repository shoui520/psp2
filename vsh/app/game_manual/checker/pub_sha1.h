/* SHA-1. */
#ifndef CHECKER_PUB_SHA1_H
#define CHECKER_PUB_SHA1_H

#include <stdint.h>

#define SHA1_BLOCK_SIZE		64
#define SHA1_DIGEST_SIZE	20

class CSha1 {
public:
	CSha1();
	virtual ~CSha1();

	struct Context {
		uint32_t state[5];
		uint64_t bitNum;
	};

	int init();
	void update(const void *data, int size);
	void final(uint8_t *digest);

	Context *m_context;
	uint8_t m_buffer[SHA1_BLOCK_SIZE];
	int m_used;

private:
	static void Transform(Context *context, const uint8_t *block);
	static void Init(Context *context)
	{
		context->state[0] = 0x67452301;
		context->state[1] = 0xefcdab89;
		context->state[2] = 0x98badcfe;
		context->state[3] = 0x10325476;
		context->state[4] = 0xc3d2e1f0;
		context->bitNum = 0;
	}
};

#endif
