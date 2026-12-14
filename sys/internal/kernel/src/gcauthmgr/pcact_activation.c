/* Descriptive source boundary preserves the original out-of-line helper calls. */
#include <kernel/threadmgr_driver.h>
#include "gcauth_errors.h"
#include <sbl/ss_mgr.h>
#include <driver/rtc.h>
#include <driver/rsa.h>
#include "pcact.h"
#include "drm_crypto.h"
#include <kernel/sysmem/utils.h>

GcAuthPcactScratch *gcAuthPcactScratchAddress;
SceConsoleId gcAuthPcactConsoleId;
GcAuthPcactChallengeWorkspace gcAuthPcactChallengeWorkspace;
unsigned char gcAuthPcactRtcRandom[20];

const unsigned char gcAuthPcactChallengeSalt[16] = {
	0xfe, 0x09, 0x4a, 0x99, 0x06, 0x96, 0x1a, 0x57,
	0xeb, 0xe0, 0x2b, 0x1d, 0xb2, 0x98, 0x2d, 0x84
};
const unsigned char gcAuthPcactChallengeMask[16] = {
	0x90, 0xab, 0x41, 0xee, 0xea, 0x3e, 0xd1, 0xec,
	0xd8, 0xc4, 0x92, 0xfd, 0x66, 0x15, 0x5e, 0x6c
};
const unsigned char gcAuthPcactEncryptChallengeSalt[16] = {
	0xca, 0x0e, 0x20, 0x6e, 0xce, 0xe6, 0xfb, 0x66,
	0x68, 0x28, 0x65, 0x42, 0xef, 0x4f, 0xf8, 0x8f
};
const unsigned char gcAuthPcactRtcSalt[16] = {
	0x77, 0x25, 0x84, 0x03, 0xa9, 0x8e, 0x8f, 0x7c,
	0xf8, 0x16, 0x59, 0xd7, 0xda, 0x5f, 0xe9, 0x59
};

const unsigned int gcAuthPcactRtcRsaModulus[64] = {
	0xa0e5dc03, 0x12b344d2, 0x2f047867, 0x4cea794c,
	0xce3262f2, 0x82182d1e, 0x864a2c33, 0x94fb39a5,
	0x5110b1cb, 0x95671005, 0xeeb0471f, 0x639785c4,
	0xd18dbdf1, 0x6b4c164f, 0x5e4c7311, 0x61fab086,
	0x83c0a9ba, 0xd1babbea, 0xf4da515d, 0xf4162561,
	0x1abc0178, 0xe7a735b6, 0xba48f415, 0xd2bd3e64,
	0x4de91b26, 0x5a1c2a0d, 0x7b74b5dc, 0xbb05a097,
	0x0bfdda50, 0x5a6d1650, 0x30f45081, 0xfd908bbb,
	0x7e1d1e02, 0x2205e899, 0xb9ab34f9, 0x76566c7f,
	0xfe5405b9, 0x1e808c7a, 0x185501f7, 0x6491fc00,
	0xb4ec1c30, 0xa3bdecc3, 0x9abba7da, 0x0d4ed236,
	0x2abd197a, 0xd163f4b4, 0xf239c960, 0xbdcd6dbd,
	0x51948195, 0xb6eb15f1, 0x942753ea, 0x9c872bee,
	0xb9eaff1c, 0x00684479, 0xc0d4a5e2, 0x931fbb52,
	0x0e92415d, 0x4a45c303, 0xa16606ab, 0x57d7cb37,
	0xf6c12b4d, 0xb2b196ad, 0xeaee2c4b, 0xe11d5891,
};

const unsigned char gcAuthPcactRtcAesKey[32] = {
	0x83, 0x5a, 0x5b, 0x02, 0xb3, 0x7e, 0x1b, 0x22,
	0x73, 0xec, 0xfe, 0x26, 0x00, 0xd7, 0x37, 0x3d,
	0x97, 0xec, 0x7f, 0xda, 0xf3, 0xce, 0x49, 0x06,
	0x41, 0x9b, 0xff, 0x6b, 0x06, 0xe5, 0xeb, 0x57,
};

const unsigned char gcAuthPcactRtcActivationAesKey[32] = {
	0xbf, 0x04, 0x10, 0xec, 0xb3, 0x07, 0xe1, 0x57,
	0x3e, 0x1c, 0x7f, 0x87, 0x32, 0x9d, 0xbc, 0x23,
	0x91, 0x4d, 0x42, 0xbf, 0xa1, 0x84, 0xa5, 0xa4,
	0x97, 0x18, 0xa8, 0x7b, 0x8b, 0xc3, 0xc3, 0x82,
};

const unsigned int gcAuthPcactRtcRsaExponent[64] = {
	0x00010001, 0x00000000, 0x00000000, 0x00000000,
	0x00000000, 0x00000000, 0x00000000, 0x00000000,
	0x00000000, 0x00000000, 0x00000000, 0x00000000,
	0x00000000, 0x00000000, 0x00000000, 0x00000000,
	0x00000000, 0x00000000, 0x00000000, 0x00000000,
	0x00000000, 0x00000000, 0x00000000, 0x00000000,
	0x00000000, 0x00000000, 0x00000000, 0x00000000,
	0x00000000, 0x00000000, 0x00000000, 0x00000000,
	0x00000000, 0x00000000, 0x00000000, 0x00000000,
	0x00000000, 0x00000000, 0x00000000, 0x00000000,
	0x00000000, 0x00000000, 0x00000000, 0x00000000,
	0x00000000, 0x00000000, 0x00000000, 0x00000000,
	0x00000000, 0x00000000, 0x00000000, 0x00000000,
	0x00000000, 0x00000000, 0x00000000, 0x00000000,
	0x00000000, 0x00000000, 0x00000000, 0x00000000,
	0x00000000, 0x00000000, 0x00000000, 0x00000000,
};
extern const unsigned char gcAuthPsmAesIv[16];

int GcAuthExecuteKirkCommand(void *output, const void *input, int command,
			    size_t size, int keyId);

int GcAuthPcactGetAuthenticatedAesKey(const GcAuthPcactKeyRequest *request)
{
	const GcAuthPcactActivationBlock *activation = request->activation;
	const GcAuthPcactRandomRecord *random = request->random;
	unsigned char *outputKey = request->outputKey;
	const unsigned char *input;
	const unsigned char *comparison;
	unsigned char *cursor;
	unsigned int index;
	int result;
	int difference;

	if (sceKernelWaitSema(gcAuthPcactSemaphore, 1, NULL) != 0)
		return SCE_GCAUTHMGR_ERROR_PCACT_AUTH_SEMAPHORE;
	if (random == NULL || activation == NULL || outputKey == NULL) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_AUTH_INVALID_ARGUMENT;
		goto finish;
	}
	if (activation->format != 32 || activation->version != 2 ||
	    activation->mode != random->mode) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_AUTH_INVALID_FORMAT;
		goto finish;
	}
	for (index = 0; index != 13; index++) {
		if (activation->reserved[index] != 0) {
			result = SCE_GCAUTHMGR_ERROR_PCACT_AUTH_INVALID_FORMAT;
			goto finish;
		}
	}
	for (index = 0; index != 16; index++)
		outputKey[index] = 0;
	gcAuthPcactScratchAddress = &gcAuthPcactScratch;
	gcAuthPcactScratch.hashInput.header.framing.size = 80;
	for (index = 0; index != 16; index++)
		gcAuthPcactScratch.hashInput.header.framing.salt[index] =
			gcAuthPcactActivationMask[index];
	input = (const unsigned char *)activation;
	for (index = 0; index != 64; index++)
		gcAuthPcactScratch.hashInput.serializedChallenge[index] = input[index];
	difference = sceSha1Digest(gcAuthPcactScratch.hashInput.header.framing.salt,
			80, &gcAuthPcactScratch);
	if (difference != 0) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_AUTH_HASH;
		goto finish;
	}
	for (index = 0; index != 16; index++)
		gcAuthPcactScratch.hashInput.serializedChallenge[index] =
			gcAuthPcactScratch.hashInput.header.sha1[index];
	if (GcAuthDrmEncrypt(gcAuthPcactScratch.hashInput.serializedChallenge,
			16, 19) != 0) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_AUTH_ENCRYPT;
		goto finish;
	}
	input = activation->authenticated.mac;
	comparison = gcAuthPcactScratch.hashInput.serializedChallenge;
	do {
		unsigned int actual = *comparison++;
		unsigned int expected = *input++;

		difference |= actual ^ expected;
	} while (input != activation->authenticated.mac + 16);
	if (difference != 0) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_AUTH_MAC_MISMATCH;
		goto finish;
	}
	for (index = 0; index != 48; index++)
		gcAuthPcactScratch.hashInput.serializedChallenge[index] =
			activation->authenticated.ciphertext[index];
	cursor = gcAuthPcactScratch.hashInput.serializedChallenge;
	for (index = 0; index != 48; index++)
		*cursor++ ^= gcAuthPcactActivationMask[index & 15];
	result = GcAuthPcactDecryptChallenge(48, 19);
	if (result != 0) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_AUTH_DECRYPT;
		goto finish;
	}
	cursor = (unsigned char *)&gcAuthPcactScratch;
	for (index = 0; index != 48; index++)
		*cursor++ ^= gcAuthPcactActivationMask[index & 15];
	for (index = 0; index != 8; index++)
		gcAuthPcactScratch.decodedKey.comparisonKey[index] =
			gcAuthPcactScratch.decodedKey.nonceHalves[1][index];
	for (index = 0; index != 8; index++)
		gcAuthPcactScratch.decodedKey.comparisonKey[index + 8] =
			gcAuthPcactScratch.decodedKey.nonceHalves[0][index];
	input = random->derivedKey;
	comparison = gcAuthPcactScratch.decodedKey.comparisonKey;
	do {
		unsigned int actual = *comparison++;
		unsigned int expected = *input++;

		result |= actual ^ expected;
	} while (input != random->derivedKey + 16);
	if (result != 0) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_AUTH_KEY_MISMATCH;
	} else {
		for (index = 0; index != 16; index++)
			outputKey[index] = random->randomKey[index];
	}
finish:
	GcAuthClearBytes(&gcAuthPcactScratch, sizeof(gcAuthPcactScratch));
	if (sceKernelSignalSema(gcAuthPcactSemaphore, 1) != 0)
		result = SCE_GCAUTHMGR_ERROR_PCACT_AUTH_SEMAPHORE;
	return result;
}

int GcAuthPcactCreateChallenge(const GcAuthPcactChallengeRequest *request)
{
	const unsigned char *entropy = request->entropy;
	const unsigned char *rtcSeconds = request->rtcSeconds;
	GcAuthPcactChallenge *output = request->output;
	GcAuthPcactRandomRecord *random = request->random;
	unsigned char consoleId[16];
	unsigned char *cursor;
	const unsigned char *input;
	unsigned int index;
	int permission;
	int result;

	if (sceKernelWaitSema(gcAuthPcactSemaphore, 1, NULL) != 0)
		return SCE_GCAUTHMGR_ERROR_PCACT_AUTH_SEMAPHORE;
	permission = sceKernelSetThreadAccessLevel(128);
	if (permission < 0) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_INVALID_ARGUMENT;
		goto signal;
	}
	if (rtcSeconds == NULL || entropy == NULL || random == NULL || output == NULL) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_AUTH_INVALID_ARGUMENT;
		goto finish;
	}
	cursor = (unsigned char *)output;
	for (index = 0; index != sizeof(*output); index++)
		cursor[index] = 0;
	cursor = (unsigned char *)random;
	for (index = 0; index != sizeof(*random); index++)
		cursor[index] = 0;
	if (sceSblAimgrGetConsoleId(&gcAuthPcactConsoleId) < 0) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_INVALID_ARGUMENT;
		goto finish;
	}
	input = (const unsigned char *)&gcAuthPcactConsoleId;
	for (index = 0; index != 16; index++)
		consoleId[index] = input[index];
	if (GcAuthGenerateRandom20(gcAuthPcactScratch.random) != 0) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_AUTH_RNG;
		goto finish;
	}
	for (index = 0; index != 16; index++)
		random->randomKey[index] = gcAuthPcactScratch.random[index];
	for (index = 0; index != 16; index++)
		gcAuthPcactScratch.hashInput.serializedChallenge[index] = random->randomKey[index];
	if (GcAuthPcactDecryptChallenge(16, 104) != 0) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_AUTH_DECRYPT;
		goto finish;
	}
	for (index = 0; index != 16; index++)
		random->derivedKey[index] = gcAuthPcactScratch.random[index];
	random->mode = 0x80;
	for (index = 0; index != 16; index++)
		gcAuthPcactChallengeWorkspace.plaintext.derivedKey[index] =
			gcAuthPcactScratch.random[index];
	for (index = 0; index != 16; index++)
		gcAuthPcactChallengeWorkspace.plaintext.salt[index] =
			gcAuthPcactChallengeSalt[index];
	for (index = 0; index != 16; index++)
		gcAuthPcactScratch.hashInput.serializedChallenge[index] = consoleId[index];
	result = GcAuthPcactDecryptChallenge(16, 104);
	if (result != 0) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_AUTH_DECRYPT;
		goto finish;
	}
	for (index = 0; index != 16; index++)
		gcAuthPcactChallengeWorkspace.plaintext.consoleDerivedKey[index] =
			gcAuthPcactScratch.random[index];
	for (index = 0; index != 8; index++)
		gcAuthPcactChallengeWorkspace.plaintext.rtcSeconds[index] = rtcSeconds[index];
	for (index = 0; index != 32; index++)
		gcAuthPcactChallengeWorkspace.plaintext.entropy[index] = entropy[index];
	gcAuthPcactChallengeWorkspace.plaintext.zeroFill[0] = 0;
	gcAuthPcactChallengeWorkspace.plaintext.zeroFill[1] = 0;
	gcAuthPcactChallengeWorkspace.plaintext.zeroFill[2] = 0;
	gcAuthPcactChallengeWorkspace.plaintext.zeroFill[3] = 0;
	gcAuthPcactChallengeWorkspace.plaintext.zeroFill[4] = 0;
	gcAuthPcactChallengeWorkspace.plaintext.zeroFill[5] = 0;
	gcAuthPcactChallengeWorkspace.plaintext.zeroFill[6] = 0;
	gcAuthPcactChallengeWorkspace.plaintext.zeroFill[7] = 0;
	input = (const unsigned char *)&gcAuthPcactChallengeWorkspace.plaintext;
	for (index = 0; index != sizeof(GcAuthPcactChallengeBody); index++)
		gcAuthPcactScratch.hashInput.serializedChallenge[index] = input[index];
	cursor = gcAuthPcactScratch.hashInput.serializedChallenge;
	for (index = 0; index != 96; index++)
		*cursor++ ^= gcAuthPcactChallengeMask[index & 15];
	result = GcAuthDrmEncrypt(gcAuthPcactScratch.hashInput.serializedChallenge, 96, 19);
	if (result != 0) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_AUTH_ENCRYPT;
		goto finish;
	}
	cursor = gcAuthPcactScratch.hashInput.serializedChallenge;
	for (index = 0; index != 96; index++)
		*cursor++ ^= gcAuthPcactChallengeMask[index & 15];
	gcAuthPcactChallengeWorkspace.encrypted.version = 1;
	gcAuthPcactChallengeWorkspace.encrypted.format = 32;
	gcAuthPcactChallengeWorkspace.encrypted.mode = 0x80;
	for (index = 0; index != 9; index++)
		gcAuthPcactChallengeWorkspace.encrypted.reserved[index] = 0;
	gcAuthPcactChallengeWorkspace.encrypted.reserved[9] = 0;
	gcAuthPcactChallengeWorkspace.encrypted.reserved[10] = 0;
	gcAuthPcactChallengeWorkspace.encrypted.reserved[11] = 0;
	gcAuthPcactChallengeWorkspace.encrypted.reserved[12] = 0;
	for (index = 0; index != 96; index++)
		gcAuthPcactChallengeWorkspace.encrypted.ciphertext[index] =
			gcAuthPcactScratch.hashInput.serializedChallenge[index];
	gcAuthPcactScratch.hashInput.header.framing.size = 128;
	gcAuthPcactScratchAddress = &gcAuthPcactScratch;
	for (index = 0; index != 16; index++)
		gcAuthPcactScratch.hashInput.header.framing.salt[index] =
			gcAuthPcactChallengeMask[index];
	input = (const unsigned char *)&gcAuthPcactChallengeWorkspace.encrypted;
	for (index = 0; index != 112; index++)
		gcAuthPcactScratch.hashInput.serializedChallenge[index] = input[index];
	result = sceSha1Digest(gcAuthPcactScratch.hashInput.header.framing.salt,
			128, &gcAuthPcactScratch);
	if (result != 0) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_AUTH_HASH;
		goto finish;
	}
	for (index = 0; index != 16; index++)
		gcAuthPcactScratch.hashInput.serializedChallenge[index] =
			gcAuthPcactScratch.hashInput.header.sha1[index];
	if (GcAuthDrmEncrypt(gcAuthPcactScratch.hashInput.serializedChallenge, 16, 19) != 0) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_AUTH_ENCRYPT;
		goto finish;
	}
	cursor = (unsigned char *)&output->packet;
	for (index = 0; index != 112; index++)
		cursor[index] = input[index];
	for (index = 0; index != 16; index++)
		output->mac[index] = gcAuthPcactScratch.hashInput.serializedChallenge[index];
finish:
	cursor = (unsigned char *)&gcAuthPcactChallengeWorkspace;
	for (index = 0; index != sizeof(gcAuthPcactChallengeWorkspace); index++)
		cursor[index] = 0;
	cursor = (unsigned char *)&gcAuthPcactScratch;
	for (index = 0; index != 184; index++)
		cursor[index] = 0;
	sceKernelSetThreadAccessLevel(permission);
signal:
	if (sceKernelSignalSema(gcAuthPcactSemaphore, 1) != 0)
		result = SCE_GCAUTHMGR_ERROR_PCACT_AUTH_SEMAPHORE;
	return result;
}

int GcAuthPcactEncryptChallenge(const GcAuthPcactEncryptChallengeRequest *request)
{
	unsigned char mode = request->mode;
	const GcAuthPcactChallengeInput *input = request->input;
	const unsigned char *rtcSeconds = request->rtcSeconds;
	GcAuthPcactEncryptedChallenge *output = request->output;
	GcAuthPcactRandomRecord *random = request->random;
	unsigned char *cursor;
	const unsigned char *source;
	unsigned int index;
	int result;

	if (sceKernelWaitSema(gcAuthPcactSemaphore, 1, NULL) != 0)
		return SCE_GCAUTHMGR_ERROR_PCACT_SEMAPHORE;
	if (rtcSeconds == NULL || input == NULL || random == NULL || output == NULL) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_INVALID_ARGUMENT;
		goto finish;
	}
	if (input->format != 16 || input->version != 0) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_INVALID_FORMAT;
		goto finish;
	}
	for (index = 0; index != 14; index++) {
		if (input->reserved[index] != 0) {
			result = SCE_GCAUTHMGR_ERROR_PCACT_INVALID_FORMAT;
			goto finish;
		}
	}
	for (index = 0; index != 128; index++)
		output->serialized[index] = 0;
	cursor = (unsigned char *)random;
	for (index = 0; index != 64; index++)
		cursor[index] = 0;
	if (GcAuthGenerateRandom20(gcAuthPcactScratch.random) != 0) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_RNG;
		goto finish;
	}
	for (index = 0; index != 16; index++)
		random->randomKey[index] = gcAuthPcactScratch.random[index];
	for (index = 0; index != 16; index++)
		gcAuthPcactScratch.hashInput.serializedChallenge[index] = random->randomKey[index];
	result = GcAuthPcactDecryptChallenge(16, 104);
	if (result != 0) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_DECRYPT;
		goto finish;
	}
	for (index = 0; index != 16; index++)
		random->derivedKey[index] = gcAuthPcactScratch.random[index];
	random->mode = mode;
	for (index = 0; index != 16; index++)
		gcAuthPcactChallengeWorkspace.plaintext.derivedKey[index] =
			gcAuthPcactScratch.random[index];
	for (index = 0; index != 16; index++)
		gcAuthPcactChallengeWorkspace.plaintext.salt[index] =
			gcAuthPcactEncryptChallengeSalt[index];
	for (index = 0; index != 8; index++)
		gcAuthPcactChallengeWorkspace.plaintext.rtcSeconds[index] = rtcSeconds[index];
	for (index = 0; index != 32; index++)
		gcAuthPcactChallengeWorkspace.plaintext.entropy[index] = input->entropy[index];
	cursor = (unsigned char *)&gcAuthPcactScratch.kirkChallenge;
	for (index = 0; index != 16; index++)
		cursor[index] = 0;
	gcAuthPcactScratch.kirkChallenge.mode = mode;
	source = (const unsigned char *)&gcAuthPcactChallengeWorkspace.plaintext;
	cursor = (unsigned char *)&gcAuthPcactScratch.kirkChallenge.plaintext;
	for (index = 0; index != 96; index++)
		cursor[index] = source[index];
	if (GcAuthExecuteKirkCommand(&gcAuthPcactScratch, &gcAuthPcactScratch,
			36, 128, 0) != 0) {
		result = SCE_GCAUTHMGR_ERROR_PCACT_ENCRYPT;
	} else {
		for (index = 0; index != 128; index++)
			output->serialized[index] =
				gcAuthPcactScratch.encryptedChallenge.serialized[index];
	}
finish:
	cursor = (unsigned char *)&gcAuthPcactChallengeWorkspace;
	for (index = 0; index != sizeof(gcAuthPcactChallengeWorkspace); index++)
		cursor[index] = 0;
	cursor = (unsigned char *)&gcAuthPcactScratch;
	for (index = 0; index != 184; index++)
		cursor[index] = 0;
	if (sceKernelSignalSema(gcAuthPcactSemaphore, 1) != 0)
		result = SCE_GCAUTHMGR_ERROR_PCACT_SEMAPHORE;
	return result;
}

int GcAuthPcactCreateRtcChallenge(const GcAuthPcactRtcChallengeRequest *request)
{
	SceSblGcAuthMgrSclkData1 *output = request->output;
	struct GcAuthAesCbcState state;
	unsigned char block[32];
	unsigned char *cursor;
	unsigned int index;
	unsigned int blockBytes;
	int result;

	if (sceKernelWaitSema(gcAuthPcactSemaphore, 1, NULL) != 0)
		return SCE_GCAUTHMGR_ERROR_SCLK_SEMAPHORE;
	if (output == NULL) {
		result = SCE_GCAUTHMGR_ERROR_SCLK_INVALID_ARGUMENT;
		goto finish;
	}
	cursor = (unsigned char *)output;
	for (index = 0; index != sizeof(*output); index++)
		cursor[index] = 0;
	result = GcAuthGenerateRandom20(gcAuthPcactRtcRandom);
	if (result != 0) {
		result = SCE_GCAUTHMGR_ERROR_SCLK_RNG;
		goto finish;
	}
	for (index = 0; index != 16; index++)
		gcAuthPcactScratch.rtcPlaintext.random[index] = gcAuthPcactRtcRandom[index];
	for (index = 0; index != 16; index++)
		gcAuthPcactScratch.rtcPlaintext.salt[index] = gcAuthPcactRtcSalt[index];
	if (SceKernelUtilsForDriver_F12B6451(&state.aes, 128, 256, gcAuthPcactRtcAesKey) >= 0) {
		blockBytes = state.aes.encryption.blockWords * 4;
		for (index = 0; index != blockBytes; index++)
			state.chain[index] = gcAuthPsmAesIv[index];
	}
	blockBytes = state.aes.encryption.blockWords * 4;
	cursor = (unsigned char *)&gcAuthPcactScratch.rtcPlaintext;
	for (index = 0; index != blockBytes; index++)
		block[index] = cursor[index] ^ state.chain[index];
	SceKernelUtilsForDriver_C2A61770(&state.aes, block, cursor);
	blockBytes = state.aes.encryption.blockWords * 4;
	for (index = 0; index != blockBytes; index++)
		state.chain[index] = cursor[index];
	for (index = 0; index != blockBytes; index++)
		block[index] = state.chain[index] ^ cursor[index + 16];
	SceKernelUtilsForDriver_C2A61770(&state.aes, block, cursor + 16);
	blockBytes = state.aes.encryption.blockWords * 4;
	for (index = 0; index != blockBytes; index++)
		state.chain[index] = cursor[index + 16];
	output->reservedPrefix[0] = 0;
	output->reservedPrefix[1] = 0;
	output->reservedPrefix[2] = 0;
	output->format = 1;
	output->version = 1;
	for (index = 0; index != 11; index++)
		output->reserved[index] = 0;
	for (index = 0; index != 32; index++)
		output->ciphertext[index] = cursor[index];
finish:
	cursor = (unsigned char *)&gcAuthPcactScratch;
	for (index = 0; index != 184; index++)
		cursor[index] = 0;
	if (sceKernelSignalSema(gcAuthPcactSemaphore, 1) != 0)
		result = SCE_GCAUTHMGR_ERROR_SCLK_SEMAPHORE;
	return result;
}

int GcAuthPcactApplyRtcActivation(const GcAuthPcactRtcActivationRequest *request)
{
	const SceSblGcAuthMgrSclkData2 *activation = request->activation;
	struct GcAuthAesCbcState state;
	MarlinRsaExponentKey key;
	MarlinRsaData signature;
	MarlinRsaData digest;
	SceRtcTick tick;
	SceRtcTick currentTick;
	SceDateTime dateTime;
	unsigned char block[32];
	unsigned char *cursor;
	unsigned char previous;
	unsigned int blockBytes;
	unsigned int index;
	unsigned long long seconds;
	int result;

	if (sceKernelWaitSema(gcAuthPcactSemaphore, 1, NULL) != 0)
		return SCE_GCAUTHMGR_ERROR_SCLK_SEMAPHORE;
	if (activation == NULL) {
		result = SCE_GCAUTHMGR_ERROR_SCLK_INVALID_ARGUMENT;
		goto finish;
	}
	result = 0;
	if (activation->challenge.format != 1) {
		result = SCE_GCAUTHMGR_ERROR_SCLK_INVALID_FORMAT;
		goto finish;
	}
	for (index = 0; index != 3; index++)
		result |= activation->challenge.reservedPrefix[index];
	result |= activation->challenge.version ^ 1;
	if (result != 0) {
		result = SCE_GCAUTHMGR_ERROR_SCLK_INVALID_FORMAT;
		goto finish;
	}
	for (index = 0; index != 11; index++) {
		if (activation->challenge.reserved[index] != 0) {
			result = SCE_GCAUTHMGR_ERROR_SCLK_INVALID_FORMAT;
			goto finish;
		}
	}
	key.modulus = (unsigned int *)gcAuthPcactRtcRsaModulus;
	key.exponent = (unsigned int *)gcAuthPcactRtcRsaExponent;
	if (sceSha256Digest(activation, 48, &gcAuthPcactScratch) != 0) {
		result = SCE_GCAUTHMGR_ERROR_SCLK_HASH;
		goto finish;
	}
	digest.data = (unsigned char *)&gcAuthPcactScratch;
	digest.size = 32;
	signature.data = (unsigned char *)activation->signature;
	signature.size = 256;
	if (GcAuthRsaVerify2048(&signature, &digest, &key, 11) != 0) {
		result = SCE_GCAUTHMGR_ERROR_SCLK_SIGNATURE;
		goto finish;
	}
	cursor = (unsigned char *)&gcAuthPcactScratch.rtcDecoded;
	for (index = 0; index != 32; index++)
		cursor[index] = activation->challenge.ciphertext[index];
	if (SceKernelUtilsForDriver_F12B6451(&state.aes, 128, 256, gcAuthPcactRtcActivationAesKey) >= 0) {
		blockBytes = state.aes.encryption.blockWords * 4;
		for (index = 0; index != blockBytes; index++)
			state.chain[index] = gcAuthPsmAesIv[index];
	}
	SceKernelUtilsForDriver_D8678061(&state.aes, cursor, block);
	blockBytes = state.aes.encryption.blockWords * 4;
	for (index = 0; index != blockBytes; index++) {
		previous = state.chain[index];
		state.chain[index] = cursor[index];
		cursor[index] = previous ^ block[index];
	}
	SceKernelUtilsForDriver_D8678061(&state.aes, cursor + 16, block);
	blockBytes = state.aes.encryption.blockWords * 4;
	for (index = 0; index != blockBytes; index++) {
		unsigned char decrypted = block[index];

		previous = cursor[index + 16];
		cursor[index + 16] = state.chain[index] ^ decrypted;
		state.chain[index] = previous;
	}
	for (index = 0; index != 8; index++)
		gcAuthPcactScratch.rtcDecoded.comparisonKey[index] =
			gcAuthPcactScratch.rtcDecoded.nonceHalves[1][index];
	for (index = 0; index != 8; index++)
		gcAuthPcactScratch.rtcDecoded.comparisonKey[index + 8] =
			gcAuthPcactScratch.rtcDecoded.nonceHalves[0][index];
	for (index = 0; index != 16; index++)
		result |= gcAuthPcactScratch.rtcDecoded.comparisonKey[index] ^
			gcAuthPcactRtcRandom[index];
	if (result != 0) {
		result = SCE_GCAUTHMGR_ERROR_SCLK_NONCE_MISMATCH;
		goto finish;
	}
	seconds = (unsigned long long)gcAuthPcactScratch.rtcDecoded.seconds[0] |
		((unsigned long long)gcAuthPcactScratch.rtcDecoded.seconds[1] << 8) |
		((unsigned long long)gcAuthPcactScratch.rtcDecoded.seconds[2] << 16) |
		((unsigned long long)gcAuthPcactScratch.rtcDecoded.seconds[3] << 24) |
		((unsigned long long)gcAuthPcactScratch.rtcDecoded.seconds[4] << 32) |
		((unsigned long long)gcAuthPcactScratch.rtcDecoded.seconds[5] << 40) |
		((unsigned long long)gcAuthPcactScratch.rtcDecoded.seconds[6] << 48) |
		((unsigned long long)gcAuthPcactScratch.rtcDecoded.seconds[7] << 56);
	tick.tick = seconds * 1000 + 62135596800000000ULL;
	if (SceRtcForDriver_7D431C87(&tick) != 0) {
		result = SCE_GCAUTHMGR_ERROR_SCLK_RTC_SET;
	} else {
		SceRtcForDriver_401C0954(&currentTick);
		sceRtcSetTick(&dateTime, &currentTick);
	}
finish:
	cursor = (unsigned char *)&gcAuthPcactScratch;
	for (index = 0; index != 184; index++)
		cursor[index] = 0;
	if (sceKernelSignalSema(gcAuthPcactSemaphore, 1) != 0)
		result = SCE_GCAUTHMGR_ERROR_SCLK_SEMAPHORE;
	return result;
}

int GcAuthInitializePcact(void)
{
	SceUID semaphore;

	GcAuthClearBytes(&gcAuthPcactScratch, sizeof(gcAuthPcactScratch));
	semaphore = sceKernelCreateSema("ScePcact", 0, 1, 1, NULL);
	gcAuthPcactSemaphore = semaphore;
	return semaphore <= 0;
}
