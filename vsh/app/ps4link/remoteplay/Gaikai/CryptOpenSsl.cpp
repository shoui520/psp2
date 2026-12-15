#include "CryptOpenSsl.h"

#include <string.h>
#include <openssl/aes.h>
#include <openssl/bn.h>
#include <openssl/crypto.h>
#include <openssl/ec.h>
#include <openssl/ecdh.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/obj_mac.h>

bool gk_aes128EcbEncrypt(unsigned char *data, unsigned int len, const unsigned char *key)
{
	AES_KEY aesKey;
	if (AES_set_encrypt_key(key, 128, &aesKey) < 0) {
		return false;
	}
	for (unsigned int i = 0; i < len; i += 16) {
		AES_ecb_encrypt(data + i, data + i, &aesKey, AES_ENCRYPT);
	}
	return true;
}

bool gk_hmacSha256(unsigned char *out, const unsigned char *data, int dataLen, const void *key, int keyLen)
{
	unsigned int outLen = 0;
	return HMAC(EVP_sha256(), key, keyLen, data, dataLen, out, &outLen) != NULL;
}

bool gk_ecdhGenerateKeyPair(unsigned char *privOut, unsigned char *pubOut)
{
	EC_KEY *key = EC_KEY_new_by_curve_name(NID_secp256k1);
	if (key == NULL) {
		return false;
	}
	if (EC_KEY_generate_key(key) != 1) {
		EC_KEY_free(key);
		EC_KEY_free(key);
		return false;
	}

	const BIGNUM *privKey = EC_KEY_get0_private_key(key);
	const EC_POINT *pubKey = EC_KEY_get0_public_key(key);
	const EC_GROUP *group = EC_KEY_get0_group(key);
	if (group == NULL || pubKey == NULL || privKey == NULL) {
		EC_KEY_free(key);
		return false;
	}

	if (EC_POINT_point2oct(group, pubKey, POINT_CONVERSION_UNCOMPRESSED, pubOut, 65, NULL) != 65) {
		EC_KEY_free(key);
		return false;
	}

	unsigned int numBytes = static_cast<unsigned int>(BN_num_bytes(privKey));
	if (numBytes > 32) {
		EC_KEY_free(key);
		return false;
	}

	unsigned int pad = 32 - numBytes;
	memset(privOut, 0, pad);
	BN_bn2bin(privKey, privOut + pad);
	EC_KEY_free(key);
	return true;
}

bool gk_ecdhComputeSharedSecret(unsigned char *secretOut, const unsigned char *privKey, const unsigned char *peerPub)
{
	EC_KEY *key = EC_KEY_new_by_curve_name(NID_secp256k1);
	if (key == NULL) {
		return false;
	}
	const EC_GROUP *group = EC_KEY_get0_group(key);
	EC_POINT *point = EC_POINT_new(group);
	BIGNUM *privBn = NULL;
	bool ok = false;

	if (point != NULL && group != NULL && EC_POINT_oct2point(group, point, peerPub, 65, NULL) == 1) {
		privBn = BN_bin2bn(privKey, 32, NULL);
		if (privBn != NULL && EC_KEY_set_private_key(key, privBn) == 1 && EC_KEY_set_public_key(key, point) == 1) {
			ok = (ECDH_compute_key(secretOut, 32, point, key, NULL) == 32);
		}
	}

	EC_KEY_free(key);
	if (point != NULL) {
		EC_POINT_free(point);
	}
	if (privBn != NULL) {
		BN_free(privBn);
	}
	CRYPTO_cleanup_all_ex_data();
	return ok;
}
