/* HMAC with SHA-1. */
#ifndef CHECKER_PUB_HMAC_H
#define CHECKER_PUB_HMAC_H

#include "pub_sha1.h"

class CHmacSha1 {
public:
	/* with a key of zeros until one is set */
	CHmacSha1();
	virtual ~CHmacSha1();

	void setKey(const void *key, int size);
	void update(const void *data, int size);
	void final(uint8_t *digest);

	CSha1 *m_sha1;
	uint8_t m_key[SHA1_BLOCK_SIZE];

private:
	void startInner()
	{
		uint8_t pad[SHA1_BLOCK_SIZE];

		m_sha1->init();
		for (int i = 0; i < SHA1_BLOCK_SIZE; i++)
			pad[i] = m_key[i] ^ 0x36;
		m_sha1->update(pad, sizeof(pad));
	}
};

#endif
