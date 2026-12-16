#include "offline_token.h"

#include "md4.h"
#include "rijndael-api-fst.h"

#include <algorithm>
#include <cstring>
#include <memory>

namespace WPS {

namespace {

static const char kTokenMagic[4] = { 'C', 'L', 'T', '0' };

/* 0x8103ed44 */
void swapEndian32(uint32_t &val)
{
	char *bytes = reinterpret_cast<char *>(&val);
	std::reverse(bytes, bytes + sizeof(uint32_t));
}

/* 0x8103ef04 */
__attribute__((noinline)) bool memEqual(const void *a, const void *b, size_t len)
{
	return std::memcmp(a, b, len) == 0;
}

/* 0x81011554 */
std::string bytesToHex(const unsigned char *data, size_t len)
{
	std::string out;
	out.reserve(2 * len);
	char hex[3];
	for (size_t i = 0; i < len; ++i) {
		SPI::snprintf(hex, sizeof(hex), "%02x", data[i]);
		out.append(hex);
	}
	return out;
}

/* 0x810115e4 */
std::string generateIV()
{
	char tickBuf[16];
	SPI::snprintf(tickBuf, sizeof(tickBuf), "%lu", SPI::getTickCountMs());
	std::string tickStr(tickBuf);

	unsigned char digest[16];
	MD4_CTX ctx;
	MD4Init(&ctx);
	MD4Update(&ctx, reinterpret_cast<const unsigned char *>(tickStr.data()), tickStr.size());
	MD4Final(digest, &ctx);
	return bytesToHex(digest, sizeof(digest));
}

/* 0x8101166c */
std::string deriveKeyHex(const unsigned char *key, size_t keyLen,
	const std::string &realm, const Logger &logger)
{
	if (key == 0 || keyLen == 0) {
		logger.error("key must not be empty");
		return std::string("");
	}
	if (realm.empty()) {
		logger.error("realm must not be empty");
		return std::string("");
	}

	std::vector<unsigned char> buf(keyLen + realm.size());
	std::memcpy(&buf[0], key, keyLen);
	std::memcpy(&buf[keyLen], realm.c_str(), realm.size());

	unsigned char digest[16];
	MD4_CTX ctx;
	MD4Init(&ctx);
	MD4Update(&ctx, &buf[0], buf.size());
	MD4Final(digest, &ctx);
	return bytesToHex(digest, sizeof(digest));
}

/* 0x81011740 */
bool initAesKey(const unsigned char *key, size_t keyLen, const std::string &realm,
	BYTE direction, keyInstance &outKey, const Logger &logger)
{
	std::string keyHex = deriveKeyHex(key, keyLen, realm, logger);
	if (keyHex.empty())
		return false;
	return makeKey(&outKey, direction, static_cast<int>(keyHex.size() * 4),
		const_cast<char *>(keyHex.data())) == 1;
}

/* 0x81011b22 */
bool decompressXml(const std::vector<unsigned char> &compressed,
	std::string &outXml, const Logger &logger)
{
	uint32_t origSize = 0;
	std::memcpy(&origSize, &compressed[0], sizeof(origSize));
	swapEndian32(origSize);

	size_t dataLen = compressed.size() - sizeof(origSize);
	logger.debug("original/compressed size is %uB/%zuB", origSize, dataLen);

	if (origSize > 20 * dataLen) {
		logger.error("wrong original size");
		return false;
	}

	std::auto_ptr<SPI::Compression> comp(SPI::Compression::newInstance(SPI::Compression::TYPE_GZIP));
	if (comp.get() == 0) {
		logger.error("couldn't get Compression instance");
		return false;
	}

	logger.debug("decompressing %zuB of data", dataLen);
	size_t dstLen = origSize;
	std::vector<char> dst(origSize);
	int err = comp->decompress(&compressed[sizeof(origSize)], dataLen,
		reinterpret_cast<unsigned char *>(&dst[0]), &dstLen);
	if (err != 0) {
		logger.error("couldn't decompress data (%d)", err);
		return false;
	}

	logger.debug("decompressed %zuB", dstLen);
	outXml = std::string(dst.begin(), dst.begin() + dstLen);
	return true;
}

} /* namespace */

/* 0x81011506 */
OfflineToken *OfflineToken::create(const ScanData &scan, const uint64_t &utcTimeMs)
{
	if (scan.aps.empty() && scan.cells.empty())
		return 0;
	return new OfflineToken(scan, utcTimeMs);
}

/* 0x810117bc */
void OfflineToken::buildXml(const Auth &auth, std::string &outXml) const
{
	buildLocationRQ(auth, LOOKUP_NONE, _scanData, outXml,
		static_cast<long>(_utcTimeMs / 1000));
}

/* 0x810117ec */
bool OfflineToken::compressXml(const Auth &auth,
	std::vector<unsigned char> &outCompressed) const
{
	std::string xml;
	buildXml(auth, xml);
	size_t origSize = xml.size();
	_logger.debug("original uncompressed size is %zuB", origSize);

	std::auto_ptr<SPI::Compression> comp(SPI::Compression::newInstance(SPI::Compression::TYPE_GZIP));
	if (comp.get() == 0) {
		_logger.error("couldn't get Compression instance");
		return false;
	}

	size_t compSize = 0;
	int err = comp->compress(reinterpret_cast<const unsigned char *>(xml.c_str()),
		origSize, 0, &compSize, SPI::Compression::LEVEL_DEFAULT);
	if (err != 0) {
		_logger.error("coudn't get compressed size (%d)", err);
		return false;
	}

	_logger.debug("estimated compressed size is %zuB", compSize);
	outCompressed.resize(compSize + sizeof(uint32_t), 0);

	uint32_t headerSize = static_cast<uint32_t>(origSize);
	swapEndian32(headerSize);
	std::memcpy(&outCompressed[0], &headerSize, sizeof(headerSize));

	err = comp->compress(reinterpret_cast<const unsigned char *>(xml.c_str()),
		origSize, &outCompressed[sizeof(uint32_t)], &compSize,
		SPI::Compression::LEVEL_DEFAULT);
	if (err != 0) {
		_logger.error("coudn't compress the RQ text (%d)", err);
		return false;
	}

	outCompressed.resize(compSize + sizeof(uint32_t));
	_logger.debug("created compressed RQ of size %zuB+%zuB",
		sizeof(uint32_t), compSize);
	return true;
}

/* 0x8101196c */
bool OfflineToken::save(const Auth &auth, const unsigned char *key, size_t keyLen,
	unsigned char **outToken, unsigned long *outTokenSize) const
{
	_logger.debug("saving token");
	if (outToken == 0 || outTokenSize == 0) {
		_logger.debug("user-provided output buffer must not be NULL");
		return false;
	}

	std::vector<unsigned char> compressed;
	if (!compressXml(auth, compressed))
		return false;

	size_t compLen = compressed.size();
	keyInstance aesKey;
	if (!initAesKey(key, keyLen, auth.realm, DIR_ENCRYPT, aesKey, _logger)) {
		_logger.error("couldn't initialize key");
		return false;
	}

	cipherInstance cipher;
	if (cipherInit(&cipher, MODE_CBC, const_cast<char *>(generateIV().c_str())) != 1) {
		_logger.error("couldn't initialize cipher");
		return false;
	}

	size_t allocSize = compLen + 4 + MAX_IV_SIZE + 16;
	unsigned char *buf = new unsigned char[allocSize];
	std::memcpy(buf, kTokenMagic, 4);
	std::memcpy(buf + 4, cipher.IV, MAX_IV_SIZE);

	int encLen = padEncrypt(&cipher, &aesKey, &compressed[0],
		static_cast<int>(compLen), buf + 4 + MAX_IV_SIZE);
	if (encLen < 0) {
		delete[] buf;
		_logger.error("padEncrypt() failed (%d)", encLen);
		return false;
	}

	size_t padLen = static_cast<size_t>(encLen) - compLen;
	_logger.debug("encrypted data+padding size is %uB+%uB",
		static_cast<unsigned int>(compLen), static_cast<unsigned int>(padLen));

	*outToken = buf;
	*outTokenSize = static_cast<unsigned long>(allocSize + padLen - 16);
	_logger.debug("successfully created token of size %uB",
		static_cast<unsigned int>(*outTokenSize));
	return true;
}

/* 0x81011c40 */
bool OfflineToken::restore(const Auth &auth, const unsigned char *key, size_t keyLen,
	const unsigned char *token, unsigned long tokenSize, std::string &outXml)
{
	Logger logger("WPS.API.OfflineToken");
	logger.debug("restoring token of size %uB", static_cast<unsigned int>(tokenSize));

	if (token == 0) {
		logger.error("passed a NULL token");
		return false;
	}
	if (tokenSize < 24) {
		logger.error("invalid token size");
		return false;
	}
	if (!memEqual(token, kTokenMagic, 4)) {
		if (logger.isErrorEnabled()) {
			std::string magic(reinterpret_cast<const char *>(token), 4);
			logger.error("invalid token format: '%s'", magic.c_str());
		}
		return false;
	}

	keyInstance aesKey;
	if (!initAesKey(key, keyLen, auth.realm, DIR_DECRYPT, aesKey, logger)) {
		logger.error("couldn't initialize key");
		return false;
	}

	unsigned char iv[MAX_IV_SIZE];
	std::memcpy(iv, token + 4, MAX_IV_SIZE);
	cipherInstance cipher;
	if (cipherInit(&cipher, MODE_CBC, const_cast<char *>(bytesToHex(iv, MAX_IV_SIZE).c_str())) != 1) {
		logger.error("couldn't initialize cipher");
		return false;
	}

	size_t encLen = tokenSize - (4 + MAX_IV_SIZE);
	std::vector<unsigned char> decrypted(encLen);
	logger.debug("decrypting %uB of data", static_cast<unsigned int>(encLen));

	int decLen = padDecrypt(&cipher, &aesKey,
		const_cast<unsigned char *>(token + 4 + MAX_IV_SIZE),
		static_cast<int>(encLen), &decrypted[0]);
	if (decLen < 0) {
		logger.error("padDecrypt() failed (%d)", decLen);
		return false;
	}

	if (logger.isDebugEnabled()) {
		logger.debug("decrypted data+padding size is %uB+%uB",
			static_cast<unsigned int>(decLen),
			static_cast<unsigned int>(encLen - static_cast<size_t>(decLen)));
	}

	decrypted.resize(static_cast<size_t>(decLen));
	return decompressXml(decrypted, outXml, logger);
}

/* 0x81011e36 */
void OfflineToken::freeToken(unsigned char *token)
{
	delete[] token;
}

} /* namespace WPS */
