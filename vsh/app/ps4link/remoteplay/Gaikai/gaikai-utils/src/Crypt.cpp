#include "Crypt.h"

#include <string.h>
#include <string>

Crypt::Crypt(unsigned int bufSize, unsigned int reservedBufSize, unsigned int blockSize,
	CryptEncryptFunc encryptFunc, const unsigned char *key, const unsigned char *iv)
	: m_buf(NULL)
	, m_generatedPos(0)
	, m_requestedPos(0)
	, m_keyPos(0)
	, m_worker(NULL)
	, m_logger(GaikaiLog::getLogger(GaikaiLog::CATEGORY_CRYPTO))
	, m_cs()
	, m_gmacCtx(NULL)
	, m_keyPosLast(0)
	, m_keyPosRollover(0)
	, m_gmacKeyPosLast(0)
	, m_gmacKeyPosRollover(0)
	, m_protocolVersion(0)
	, m_keyIndex(1)
	, m_lastKeyChangePos(0)
	, m_keyHistory()
{
	m_reservedBufSize = reservedBufSize;
	m_blockSize = blockSize;
	m_encryptFunc = encryptFunc;
	m_bufSize = ((blockSize + bufSize - 1) / blockSize) * blockSize;
	memcpy(m_key, key, 16);
	memcpy(m_iv, iv, 16);
	memset(m_baseKey, 0, sizeof(m_baseKey));
}

void Crypt::xorBytes(unsigned char *dst, const unsigned char *src, unsigned int len)
{
	while (len != 0) {
		--len;
		*dst++ ^= *src++;
	}
}

void Crypt::xorFromRing(unsigned char *data, unsigned int len, unsigned int offset)
{
	unsigned char *ringPtr = m_buf + offset;
	if (offset + len > m_bufSize) {
		unsigned int firstPart = m_bufSize - offset;
		xorBytes(data, ringPtr, firstPart);
		xorBytes(data + firstPart, m_buf, len - firstPart);
	} else {
		xorBytes(data, ringPtr, len);
	}
}

void Crypt::ensureKeystream(uint64_t requiredPos)
{
	uint64_t target = ((m_keyPos + m_bufSize - m_reservedBufSize) / m_blockSize) * m_blockSize;
	if (target > m_requestedPos) {
		m_requestedPos = target;
		m_worker->requestUpTo(target);
	}
	while (requiredPos > m_generatedPos) {
		m_generatedPos = m_worker->waitFor(requiredPos);
	}
}

void Crypt::alignKeyPos()
{
	if ((m_keyPos & 0xF) != 0) {
		m_keyPos = (m_keyPos + 15) & ~0xFULL;
	}
}

bool Crypt::encrypt(unsigned char *data, unsigned int dataSize, uint64_t *outKeyPos)
{
	if (m_protocolVersion > 6) {
		AutoLock lock(&m_cs);
		if (dataSize > m_bufSize - m_reservedBufSize - m_blockSize) {
			m_logger->error("dataSize larger then mBufSize - mReservedBufSize - mBlockSize");
			return false;
		}
		uint64_t startPos = m_keyPos;
		unsigned int offset = (unsigned int)((m_keyPos + 16) % m_bufSize);
		xorFromRing(data, dataSize, offset);
		m_keyPos += dataSize + 16;
		alignKeyPos();
		*outKeyPos = startPos;
		return true;
	}

	if (dataSize > m_bufSize - m_reservedBufSize - m_blockSize) {
		m_logger->error("dataSize larger then mBufSize - mReservedBufSize - mBlockSize");
		return false;
	}
	uint64_t startPos = m_keyPos;
	ensureKeystream(startPos + dataSize);
	unsigned int offset = (unsigned int)(m_keyPos % m_bufSize);
	xorFromRing(data, dataSize, offset);
	m_keyPos += dataSize;
	*outKeyPos = startPos;
	return true;
}

bool Crypt::decrypt(unsigned char *data, unsigned int dataSize, uint64_t keyPos)
{
	if (m_protocolVersion > 6) {
		AutoLock lock(&m_cs);
		if (dataSize > m_bufSize - m_reservedBufSize - m_blockSize) {
			m_logger->error("dataSize larger then mBufSize - mReservedBufSize - mBlockSize");
			return false;
		}
		if (keyPos > m_keyPos) {
			m_keyPos = keyPos;
		}
		if (keyPos + m_reservedBufSize < m_keyPos) {
			m_logger->error("keyPos + reservedBufSize < mKeyPos");
			return false;
		}
		unsigned int offset = (unsigned int)((keyPos + 16) % m_bufSize);
		xorFromRing(data, dataSize, offset);
		return true;
	}

	if (dataSize > m_bufSize - m_reservedBufSize - m_blockSize) {
		m_logger->error("dataSize larger then mBufSize - mReservedBufSize - mBlockSize");
		return false;
	}
	if (keyPos > m_keyPos) {
		m_keyPos = keyPos;
	}
	ensureKeystream(m_keyPos + dataSize);
	if (keyPos + m_reservedBufSize < m_keyPos) {
		m_logger->error("keyPos + reservedBufSize < mKeyPos");
		return false;
	}
	unsigned int offset = (unsigned int)(keyPos % m_bufSize);
	xorFromRing(data, dataSize, offset);
	return true;
}

bool Crypt::calculateSha256(const void *data, size_t len, unsigned char *out16)
{
	unsigned char digest[32];
	memset(digest, 0, sizeof(digest));
	if (EVP_Digest(data, len, digest, NULL, EVP_sha256(), NULL) != 1) {
		m_logger->error("Crypt::calculateSha256 - failed to calulate message digest");
		return false;
	}
	for (int i = 0; i < 16; ++i) {
		out16[i] = digest[i] ^ digest[i + 16];
	}
	return true;
}

bool Crypt::init()
{
	m_buf = new unsigned char[m_bufSize];
	if (m_buf == NULL) {
		m_logger->error("Allocating cryptBuffer Failed");
		return false;
	}
	if ((m_blockSize & 0xF) != 0 || (m_bufSize % m_blockSize) != 0) {
		m_logger->error("BlockSize not evenly divisible by EncKeySize, or mBufSize not event divisible by mBlockSize");
		delete[] m_buf;
		m_buf = NULL;
		return false;
	}
	if (m_bufSize < m_blockSize + m_reservedBufSize) {
		m_logger->error("mBufSize is less than a blocksize + reserved buff size.");
		delete[] m_buf;
		m_buf = NULL;
		return false;
	}

	m_worker = new CryptWorker(m_buf, m_bufSize, m_blockSize, m_encryptFunc, m_key, m_iv);
	m_requestedPos = m_bufSize - m_reservedBufSize;
	m_worker->requestUpTo(m_requestedPos);

	unsigned char newKey[16];
	unsigned char input[32];
	memset(newKey, 0, sizeof(newKey));
	memset(input, 0, sizeof(input));
	memcpy(input, m_key, 16);
	memcpy(input + 16, m_iv, 16);
	if (!calculateSha256(input, sizeof(input), newKey)) {
		m_logger->error("Crypt::init - failed to calculate new key for authentication");
		return false;
	}
	memcpy(m_key, newKey, 16);
	memcpy(m_baseKey, m_key, 16);
	return true;
}

Crypt::~Crypt()
{
	if (m_worker != NULL) {
		delete m_worker;
	}
	if (m_buf != NULL) {
		delete[] m_buf;
	}
	if (m_gmacCtx != NULL) {
		EVP_CIPHER_CTX_free(m_gmacCtx);
		m_gmacCtx = NULL;
	}
}

bool Crypt::deriveKeys(unsigned char *outKey, unsigned char *outIv, unsigned char type,
	const unsigned char *handshakeKey, const void *secret, HmacFunc hmacFunc)
{
	unsigned char msg[21];
	unsigned char *buf = new unsigned char[21];
	(void)msg;
	buf[0] = 1;
	buf[1] = type;
	buf[2] = 0;
	memcpy(buf + 3, handshakeKey, 16);
	buf[19] = 1;
	buf[20] = 0;
	unsigned char digest[32];
	if (hmacFunc(digest, buf, 21, secret, 32)) {
		memcpy(outKey, digest, 16);
		memcpy(outIv, digest + 16, 16);
		delete[] buf;
		return true;
	}
	delete[] buf;
	return false;
}

void Crypt::getKeyPos(uint64_t *outKeyPos)
{
	AutoLock lock(&m_cs);
	*outKeyPos = m_keyPos;
}

bool Crypt::getKeyPos(uint32_t keyPos32, uint64_t *outKeyPos)
{
	if (m_keyPosLast > 0xC0000000U) {
		m_keyPosLast = keyPos32;
		++m_keyPosRollover;
		m_logger->info("Crypt::getKeyPos - mKeyPosRollover = %u, mKeyPosLast = %u", m_keyPosRollover, keyPos32);
	}
	uint32_t rollover;
	if (m_keyPosLast < 0x40000000U && keyPos32 > 0xC0000000U) {
		rollover = m_keyPosRollover - 1;
	} else {
		rollover = m_keyPosRollover;
		m_keyPosLast = keyPos32;
	}
	uint64_t fullPos = ((uint64_t)rollover << 32) + keyPos32;
	if (fullPos > m_bufSize && m_requestedPos - m_bufSize > fullPos) {
		m_logger->info("Crypt::getKeyPos - key pos is whole buffer behind");
		return false;
	}
	*outKeyPos = fullPos;
	return true;
}

uint64_t Crypt::advanceKeyPos32(uint32_t keyPos32)
{
	if (m_keyPosLast > 0xC0000000U && keyPos32 < 0x40000000U) {
		++m_keyPosRollover;
	}
	m_keyPosLast = keyPos32;
	return ((uint64_t)m_keyPosRollover << 32) + keyPos32;
}

uint64_t Crypt::getGmacKeyPos(uint32_t keyPos32)
{
	if (m_gmacKeyPosLast > 0xC0000000U && keyPos32 < 0x40000000U) {
		m_gmacKeyPosLast = keyPos32;
		++m_gmacKeyPosRollover;
	}
	uint32_t rollover;
	if (m_gmacKeyPosLast < 0x40000000U && keyPos32 > 0xC0000000U) {
		rollover = m_gmacKeyPosRollover - 1;
	} else {
		rollover = m_gmacKeyPosRollover;
		m_gmacKeyPosLast = keyPos32;
	}
	return ((uint64_t)rollover << 32) + keyPos32;
}

void Crypt::advanceAndAlignKeyPos(unsigned int delta)
{
	AutoLock lock(&m_cs);
	m_keyPos += delta;
	alignKeyPos();
}

bool Crypt::setupGmacContext(uint32_t protocolVersion)
{
	m_protocolVersion = protocolVersion;
	m_gmacCtx = EVP_CIPHER_CTX_new();
	if (EVP_EncryptInit_ex(m_gmacCtx, EVP_aes_128_gcm(), NULL, NULL, NULL) != 1) {
		m_logger->error("Crypt::setupGmacContext - failed to initialize");
		return false;
	}
	if (EVP_CIPHER_CTX_ctrl(m_gmacCtx, EVP_CTRL_GCM_SET_IVLEN, 16, NULL) != 1) {
		m_logger->error("Crypt::setupGmacContext - failed to set block size. Size of mIv = %d", 16);
		return false;
	}
	return true;
}

void Crypt::calculateIv(uint64_t blockIndex, unsigned char *outIv)
{
	uint64_t idx = blockIndex;
	const unsigned char *idxBytes = (const unsigned char *)&idx;
	memcpy(outIv, m_iv, 16);
	for (int i = 0; i < 8; ++i) {
		unsigned int sum = (unsigned int)outIv[i] + idxBytes[i];
		if (sum <= 0xFF) {
			outIv[i] = (unsigned char)sum;
		} else {
			int pos = i;
			do {
				outIv[pos++] = (unsigned char)(sum % 256);
				if (pos >= 16) {
					pos = 0;
				}
				sum = (unsigned int)outIv[pos] + 1;
				outIv[pos] = (unsigned char)sum;
			} while (sum > 0xFF);
		}
	}
}

void Crypt::calculateIvFromKeyPos(uint64_t keyPos, unsigned char *outIv)
{
	calculateIv(keyPos >> 4, outIv);
}

bool Crypt::generateNewKey(uint64_t blockIndex, unsigned char *outKey)
{
	unsigned char iv[16];
	unsigned char input[32];
	memset(iv, 0, sizeof(iv));
	memset(input, 0, sizeof(input));
	calculateIv(blockIndex, iv);
	memcpy(input, m_baseKey, 16);
	memcpy(input + 16, iv, 16);
	if (!calculateSha256(input, sizeof(input), outKey)) {
		m_logger->error("Crypt::generateNewKey - failed to calculate sha256 and fold");
		return false;
	}
	return true;
}

bool Crypt::calculateGmac(const void *data, size_t dataSize, uint64_t keyPos,
	unsigned char *outGmac, const unsigned char *expectedGmac, int *outCmpResult)
{
	AutoLock lock(&m_cs);
	uint64_t insertedKeyIndex = 0;
	uint64_t savedKeyIndex = 0;
	unsigned char savedKey[16];
	memset(savedKey, 0, sizeof(savedKey));
	uint64_t savedLastKeyChangePos = 0;
	memcpy(savedKey, m_key, 16);

	KeyHistoryEntry entry;
	memset(&entry, 0, sizeof(entry));
	unsigned char *activeKey = m_key;

	if (keyPos > 45000ULL * m_keyIndex) {
		savedKeyIndex = m_keyIndex;
		m_keyIndex = keyPos / 45000ULL;
		unsigned char newKey[16];
		memset(newKey, 0, sizeof(newKey));
		if (!generateNewKey(44910ULL * m_keyIndex, newKey)) {
			m_logger->error("Crypt::calculateGmac - failed to calculate new key");
			return false;
		}
		savedLastKeyChangePos = m_lastKeyChangePos;
		entry.pos = m_lastKeyChangePos;
		memcpy(entry.key, m_key, 16);
		m_lastKeyChangePos = 45000ULL * m_keyIndex;
		insertedKeyIndex = m_keyIndex;
		m_keyHistory.insert(std::pair<uint64_t, KeyHistoryEntry>(m_keyIndex, entry));
		++m_keyIndex;
		if (m_keyHistory.size() > 5) {
			m_keyHistory.erase(m_keyHistory.begin());
		}
		memcpy(m_key, newKey, 16);
	}

	if (m_keyIndex > 1 && keyPos <= m_lastKeyChangePos) {
		memset(&entry, 0, sizeof(entry));
		for (std::map<uint64_t, KeyHistoryEntry>::reverse_iterator it = m_keyHistory.rbegin();
			it != m_keyHistory.rend(); ++it) {
			entry = it->second;
			if (keyPos >= entry.pos) {
				if (keyPos - entry.pos <= 45000ULL) {
					activeKey = entry.key;
				} else {
					savedKeyIndex = m_keyIndex;
					m_keyIndex = keyPos / 45000ULL;
					unsigned char newKey[16];
					memset(newKey, 0, sizeof(newKey));
					if (!generateNewKey(44910ULL * m_keyIndex, newKey)) {
						m_logger->error("Crypt::calculateGmac - failed to calculate new key");
						return false;
					}
					memcpy(m_key, newKey, 16);
					savedLastKeyChangePos = m_lastKeyChangePos;
					m_lastKeyChangePos = 45000ULL * m_keyIndex;
				}
				break;
			}
		}
	}

	int outLen = 0;
	unsigned char iv[16];
	memset(iv, 0, sizeof(iv));
	calculateIv(keyPos >> 4, iv);

	if (EVP_EncryptInit_ex(m_gmacCtx, NULL, NULL, activeKey, iv) != 1) {
		m_logger->error("Crypt::calculateGmac - failed to specify key and IV");
		return false;
	}
	if (EVP_EncryptUpdate(m_gmacCtx, NULL, &outLen, (const unsigned char *)data, (int)dataSize) != 1) {
		m_logger->error("Crypt::calculateGmac - failed to specify AAD. outLen = %d", outLen);
		return false;
	}
	if (EVP_EncryptFinal_ex(m_gmacCtx, NULL, &outLen) != 1) {
		m_logger->error("Crypt::calculateGmac - zero padding failed. outLen = %d", outLen);
		return false;
	}
	if (EVP_CIPHER_CTX_ctrl(m_gmacCtx, EVP_CTRL_GCM_GET_TAG, 4, outGmac) != 1) {
		m_logger->error("Crypt::calculateGmac - failed to fetch GMAC");
		return false;
	}

	if (expectedGmac != NULL) {
		int cmp = memcmp(expectedGmac, outGmac, 4);
		*outCmpResult = cmp;
		if (cmp != 0) {
			m_keyIndex = savedKeyIndex;
			m_lastKeyChangePos = savedLastKeyChangePos;
			m_keyHistory.erase(insertedKeyIndex);
			memcpy(m_key, savedKey, 16);
			return false;
		}
	}

	ensureKeystream(m_keyPos + dataSize + 16);
	return true;
}

