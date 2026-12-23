#include <stddef.h>
#include <std/string.h>
#include "pub_hmac.h"

void CHmacSha1::setKey(const void *key, int size)
{
	sce_paf_memset(m_key, 0, sizeof(m_key));
	if (size > 0) {
		if (size > SHA1_BLOCK_SIZE) {
			m_sha1->init();
			m_sha1->update(key, size);
			m_sha1->final(m_key);
		} else {
			sce_paf_memcpy(m_key, key, size);
		}
	}
	startInner();
}

CHmacSha1::CHmacSha1() : m_sha1(NULL)
{
	m_sha1 = new CSha1;
	sce_paf_memset(m_key, 0, sizeof(m_key));
	startInner();
}

CHmacSha1::~CHmacSha1()
{
	delete m_sha1;
}

void CHmacSha1::update(const void *data, int size)
{
	m_sha1->update(data, size);
}

void CHmacSha1::final(uint8_t *digest)
{
	uint8_t pad[SHA1_BLOCK_SIZE];

	m_sha1->final(digest);
	m_sha1->init();
	for (int i = 0; i < SHA1_BLOCK_SIZE; i++)
		pad[i] = m_key[i] ^ 0x5c;
	m_sha1->update(pad, sizeof(pad));
	m_sha1->update(digest, SHA1_DIGEST_SIZE);
	m_sha1->final(digest);
}
