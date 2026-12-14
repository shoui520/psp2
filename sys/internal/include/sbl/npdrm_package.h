/* Package file headers; multibyte members retain big-endian order. */
#pragma once

#include <stddef.h>
#include <stdint.h>

/* SceNpDrm package error codes (facility SCE_ERROR_FACILITY_NPDRM = 0x087). */
#define SCE_NPDRM_PACKAGE_ERROR_INVALID_HEADER		-2138632189 /* 0x80871003 */
#define SCE_NPDRM_PACKAGE_ERROR_INVALID_SIGNATURE	-2138632188 /* 0x80871004 */
#define SCE_NPDRM_PACKAGE_ERROR_INVALID_KEY_ID		-2138632186 /* 0x80871006 */
#define SCE_NPDRM_PACKAGE_ERROR_UNSUPPORTED_PACKAGE	-2138632185 /* 0x80871007 */
#define SCE_NPDRM_PACKAGE_ERROR_BUFFER_TOO_SMALL	-2138632172 /* 0x80871014 */
#define SCE_NPDRM_PACKAGE_ERROR_INVALID_CONTEXT_ID	-2138632164 /* 0x8087101C */
#define SCE_NPDRM_PACKAGE_ERROR_CONTENT_ID_MISMATCH	-2138632163 /* 0x8087101D */
#define SCE_NPDRM_PACKAGE_ERROR_RIF_SIGNATURE_FAILED	-2138632162 /* 0x8087101E */
#define SCE_NPDRM_PACKAGE_ERROR_KEY_DECRYPT_FAILED	-2138632161 /* 0x8087101F */
#define SCE_NPDRM_PACKAGE_ERROR_INVALID_KEY_METADATA	-2138632160 /* 0x80871020 */
#define SCE_NPDRM_PACKAGE_ERROR_INVALID_ARGUMENT	-2138630144 /* 0x80871800 */

struct NpDrmPackageDigest {
	uint8_t cmacHash[16];
	uint8_t signature[40];
	uint8_t sha1Tail[8];
};

struct NpDrmPackageMainHeader {
	uint32_t magic;
	uint16_t revision;
	uint16_t type;
	uint32_t metadataOffset;
	uint32_t metadataCount;
	uint32_t metadataSize;
	uint32_t itemCount;
	uint64_t totalSize;
	uint64_t dataOffset;
	uint64_t dataSize;
	char contentId[48];
	uint8_t digest[16];
	uint8_t initialVector[16];
	struct NpDrmPackageDigest headerDigest;
};

_Static_assert(sizeof(struct NpDrmPackageDigest) == 64,
	"package digest ABI");
_Static_assert(sizeof(struct NpDrmPackageMainHeader) == 192,
	"package main header ABI");
_Static_assert(offsetof(struct NpDrmPackageMainHeader, revision) == 4,
	"package revision ABI");
_Static_assert(offsetof(struct NpDrmPackageMainHeader, initialVector) == 112,
	"package initial vector ABI");
