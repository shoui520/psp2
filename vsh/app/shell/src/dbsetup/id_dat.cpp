/*
 * id_dat.cpp: memory-card ux0:id.dat reader, writer, HMAC-SHA1 digest verifier,
 * MID generator, and OpenPSID-derived DID generator (0x813613E4..0x81362107).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string>
#include <dir/dir.h>
#include <kernel/threadmgr.h>
extern "C" {
#include <kernel/openpsid.h>
#include <libsfmt19937.h>
}
#include <libsha1.h>
#include <libhmac.h>
#include <ini_file_processor/ini_file_processor.h>
#include "dbsetup_internal.h"

#define ID_DAT_INI_POOL_SIZE		4096U
#define ID_DAT_INI_OPEN_FLAGS		0x300006
#define ID_DAT_KEY_LEN			10U
#define ID_DAT_XOR_MASK			0x7FU
#define ID_DAT_INVALID_MID		"INVALID_MID"
#define ID_DAT_INVALID_DIGEST		"INVALID_DIGEST"
#define ID_DAT_NVS_AREA_STORAGE		5
#define ID_DAT_NVS_STORAGE_EXTERNAL	0x01

#define ID_DAT_FIELD_MID		0x01U
#define ID_DAT_FIELD_DID		0x02U
#define ID_DAT_FIELD_AID		0x04U
#define ID_DAT_FIELD_OID		0x08U
#define ID_DAT_FIELD_SVR		0x10U

extern "C" {
extern int vshSblAimgrIsCEX(void);
extern int sceSblPmMgrGetCurrentMode(char *outMode);
extern int vshSysconIsIduMode(void);
extern int vshNpDrmIsLooseAccountBind(void);
extern int vshSysconIsMCEmuCapable(void);
extern SceUInt32 vshSblSsGetNvsData(int area, void *buf, SceSize size);
extern SceUInt32 SceThreadmgr_47F6DE49(void);
extern unsigned long long sce_paf_strtoull(const char *str, char **endptr, int base);
}

/* 0x81547530: cached result of account-binding mode check (-1 = uninitialized) */
static int s_accountBoundModeCache = -1;

#define ID_DAT_HEX_DIGITS	"0123456789abcdef"

/* a nibble's hex digit */
static inline unsigned char idDatHexDigit(unsigned int nibble)
{
	return ID_DAT_HEX_DIGITS[nibble & 0x0FU];
}

/* 0x813620F8 */
static void *idDatIniAlloc(SceSize size, void *context)
{
	(void)context;
	return sce_paf_malloc(size);
}

/* 0x81362100 */
static void idDatIniFree(void *ptr, void *context)
{
	(void)context;
	sce_paf_free(ptr);
}

/* whether the system is in its manufacturing mode */
static inline bool idDatIsManufacturingMode(void)
{
	char mode = 0;

	sceSblPmMgrGetCurrentMode(&mode);
	return mode != 0;
}

/* 0x813613E4 */
bool shellIdDatIsAccountBoundMode(void)
{
	int cached = s_accountBoundModeCache;
	if (cached < 0) {
		cached = 0;
		if (vshSblAimgrIsCEX() != 0) {
			if (!idDatIsManufacturingMode() && vshSysconIsIduMode() == 0)
				cached = (vshNpDrmIsLooseAccountBind() != 1) ? 1 : 0;
		}
		s_accountBoundModeCache = cached;
	}
	return cached != 0;
}

/* 0x81361450: open or create <prefix>id.dat via SceIniFileProcessor */
static int idDatOpenIni(const char *devicePrefix, IniFileProcessor *processor, bool readOnly)
{
	char pathBuf[64];
	const char *targetPath = "ux0:id.dat";
	if (devicePrefix != NULL) {
		sce_paf_snprintf(pathBuf, sizeof(pathBuf), "%sid.dat", devicePrefix);
		targetPath = pathBuf;
	}

	IniAllocatorOps allocOps;
	allocOps.alloc = idDatIniAlloc;
	allocOps.free = idDatIniFree;

	IniConfig config;
	config.poolSize = ID_DAT_INI_POOL_SIZE;
	config.reserved = ID_DAT_INI_POOL_SIZE;
	config.ops = &allocOps;

	int err = processor->initialize(&config);
	if (err == 0) {
		const char *mode = readOnly ? "r" : "rw";
		err = processor->open(targetPath, mode, ID_DAT_INI_OPEN_FLAGS);
		if (err == SCE_INI_FILE_PROCESSOR_ERROR_NO_FILE_NAME && !readOnly)
			return processor->create(targetPath, "rw", ID_DAT_INI_OPEN_FLAGS);
	}
	return err;
}

/* 0x8136150E: compute 40-char hex HMAC-SHA1 over hex(AID)+MID+DID */
static paf::string idDatComputeDigest(const ShellActivationInfo *info)
{
	paf::string message;
	const unsigned char *aidBytes = (const unsigned char *)&info->aid;
	for (int i = 0; i < 8; ++i) {
		message.append(1, idDatHexDigit(aidBytes[i] >> 4));
		message.append(1, idDatHexDigit(aidBytes[i]));
	}

	message.append(paf::string("+") + info->mid + "+" + info->did);

	unsigned char hmacKey[ID_DAT_KEY_LEN] = {
		0x31, 0x10, 0x05, 0x10, 0xE1, 0x39, 0xAA, 'z', 'F', 'I'
	};
	for (unsigned int i = 0; i < ID_DAT_KEY_LEN; ++i)
		hmacKey[i] ^= ID_DAT_XOR_MASK;

	unsigned char rawDigest[SCE_HMAC_SHA1_DIGEST_SIZE] = "";
	sceHmacSha1Digest(hmacKey, ID_DAT_KEY_LEN, message.c_str(),
			  (SceUInt32)message.size(), rawDigest);

	paf::string hexDigest;
	for (unsigned int i = 0; i < SCE_HMAC_SHA1_DIGEST_SIZE; ++i) {
		hexDigest.append(1, idDatHexDigit(rawDigest[i] >> 4));
		hexDigest.append(1, idDatHexDigit(rawDigest[i]));
	}
	return hexDigest;
}

/* 0x8136191A: read MID/DID/AID/OID/SVR/DIG entries and verify HMAC digest */
static int idDatReadEntries(IniFileProcessor *processor, ShellActivationInfo *outInfo)
{
	paf::string storedDigest;
	paf::string computedDigest;
	int err;
	bool digestMatches;

	for (;;) {
		char key[128] = "";
		char value[256] = "";

		err = processor->next(key, value, sizeof(value));
		if (err == INI_RESULT_STREAM_END || err == SCE_INI_FILE_PROCESSOR_ERROR_EMPTY)
			break;
		if (err != 0)
			goto out;

		if (sce_paf_strcmp(key, "MID") == 0) {
			outInfo->mid = value;
		} else if (sce_paf_strcmp(key, "DID") == 0) {
			outInfo->did = value;
		} else if (sce_paf_strcmp(key, "AID") == 0) {
			char *end = NULL;

			outInfo->aid = sce_paf_strtoull(value, &end, 16);
		} else if (sce_paf_strcmp(key, "OID") == 0) {
			outInfo->oid = value;
		} else if (sce_paf_strcmp(key, "SVR") == 0) {
			char *end = NULL;

			outInfo->svr = (int)sce_paf_strtoul(value, &end, 16);
		} else if (sce_paf_strcmp(key, "DIG") == 0) {
			storedDigest = value;
		}
	}

	computedDigest = idDatComputeDigest(outInfo);
	digestMatches = storedDigest == computedDigest;
	outInfo->hasDigest = !digestMatches;
	err = 0;
	if (outInfo->hasDigest)
		outInfo->oid.clear();
out:
	return err;
}

/* 0x81361B3E (console_info.h entry point) */
int shellActivationRead(ShellActivationInfo *info, const char *devicePrefix)
{
	IniFileProcessor processor;
	int err = idDatOpenIni(devicePrefix, &processor, true);
	if (err == 0)
		err = idDatReadEntries(&processor, info);
	processor.close();
	return err;
}

/* 0x81361B94: update selected fields in <prefix>id.dat and refresh DIG */
int shellIdDatWriteEx(const ShellActivationInfo *info, SceUInt32 fieldMask,
		      SceUInt8 forceWrite, const char *devicePrefix,
		      SceUInt8 writeInvalidDigest)
{
	if (forceWrite == 0 && !shellIdDatIsAccountBoundMode())
		return 0;

	if (idDatIsManufacturingMode())
		return 0;

	IniFileProcessor processor;
	ShellActivationInfo current;
	int err = idDatOpenIni(devicePrefix, &processor, false);

	if (err == 0) {
		err = idDatReadEntries(&processor, &current);
		if (err == 0 && (forceWrite != 0 || current.aid == 0)) {
			bool digestFieldsChanged = false;

			if ((fieldMask & ID_DAT_FIELD_MID) != 0) {
				bool sameMid = current.mid == info->mid.c_str();

				if (!sameMid) {
					err = processor.set("MID", info->mid.c_str());
					if (err != 0)
						goto close;
					current.mid = info->mid;
					digestFieldsChanged = true;
				}
			}
			if ((fieldMask & ID_DAT_FIELD_DID) != 0 && current.did != info->did.c_str()) {
				err = processor.set("DID", info->did.c_str());
				if (err != 0)
					goto close;
				current.did = info->did;
				digestFieldsChanged = true;
			}
			if ((fieldMask & ID_DAT_FIELD_AID) != 0 && current.aid != info->aid) {
				char aid[64] = "";

				sce_paf_snprintf(aid, sizeof(aid), "%016llx", info->aid);
				err = processor.set("AID", aid);
				if (err != 0)
					goto close;
				current.aid = info->aid;
				digestFieldsChanged = true;
			}
			if ((fieldMask & ID_DAT_FIELD_OID) != 0 && current.oid != info->oid.c_str()) {
				err = processor.set("OID", info->oid.c_str());
				if (err != 0)
					goto close;
			}
			if ((fieldMask & ID_DAT_FIELD_SVR) != 0 && current.svr != info->svr) {
				char svr[64] = "";

				sce_paf_snprintf(svr, sizeof(svr), "%08X", info->svr);
				err = processor.set("SVR", svr);
				if (err != 0)
					goto close;
			}
			if (digestFieldsChanged) {
				paf::string digest = writeInvalidDigest
					? paf::string(ID_DAT_INVALID_DIGEST)
					: idDatComputeDigest(&current);

				err = processor.set("DIG", digest.c_str());
				if (err != 0)
					goto close;
			}
			err = processor.flush();
		}
	}
close:
	processor.close();
	return err;
}

/* 0x81361F44 */
int shellIdDatWrite(const ShellActivationInfo *info, SceUInt32 fieldMask,
		    SceUInt8 forceWrite, const char *devicePrefix)
{
	return shellIdDatWriteEx(info, fieldMask, forceWrite, devicePrefix, 0);
}

/* marks the id.dat of a card being written to as not yet valid (the recovery plugin's) */
int shellIdDatInvalidateMid(const char *devicePrefix)
{
	ShellActivationInfo info;

	info.mid.assign(ID_DAT_INVALID_MID, sce_paf_strlen(ID_DAT_INVALID_MID));
	return shellIdDatWriteEx(&info, 0xFFFFFFFFU, 1, devicePrefix, 1);
}

/* 0x81361F56: generate a 32-hex-character random memory-card ID using SFMT-19937 */
int shellIdDatGenerateMid(paf::string *outMid)
{
	SceSfmt19937Context rngCtx;
	SceUInt64 randWords[2];
	int err;

	err = sceSfmt19937InitGenRand(&rngCtx, SceThreadmgr_47F6DE49());
	if (err != 0)
		return err;

	randWords[0] = sceSfmt19937GenRand64(&rngCtx);
	sceKernelDelayThread(((SceUInt32)randWords[0] % 100U) + 1U);

	err = sceSfmt19937InitGenRand(&rngCtx, SceThreadmgr_47F6DE49());
	if (err != 0)
		return err;

	randWords[1] = sceSfmt19937GenRand64(&rngCtx);

	const unsigned char *rawBytes = (const unsigned char *)randWords;
	for (unsigned int i = 0; i < sizeof(randWords); ++i) {
		outMid->append(1, idDatHexDigit(rawBytes[i] >> 4));
		outMid->append(1, idDatHexDigit(rawBytes[i]));
	}
	return 0;
}

/* 0x8136201C: derive 40-hex-character device ID as SHA-1(OpenPSID) */
int shellIdDatGenerateDid(paf::string *outDid)
{
	SceKernelOpenPsId openPsId = { { 0 } };
	int err = sceKernelGetOpenPsId(&openPsId);
	if (err != 0)
		return err;

	unsigned char digest[SCE_SHA1_DIGEST_SIZE] = "";
	err = sceSha1Digest(&openPsId, sizeof(openPsId), digest);
	if (err != 0)
		return err;

	for (unsigned int i = 0; i < SCE_SHA1_DIGEST_SIZE; ++i) {
		outDid->append(1, idDatHexDigit(digest[i] >> 4));
		outDid->append(1, idDatHexDigit(digest[i]));
	}
	return 0;
}

/* whether the system can use its internal storage as the memory card */
bool shellIdDatIsMemoryCardEmulationCapable(void)
{
	return vshSysconIsMCEmuCapable() != 0;
}

/* whether ux0: is a memory card in the slot, and mounted */
bool shellIdDatIsExternalCardMounted(void)
{
	SceUInt8 storage[8];

	storage[0] = 0xFF;
	if (vshSblSsGetNvsData(ID_DAT_NVS_AREA_STORAGE, storage, 1) != 0 ||
	    (storage[0] & ID_DAT_NVS_STORAGE_EXTERNAL) != 0) {
		if (paf::Dir::IsExist("ux0:"))
			return true;
	}
	return false;
}
