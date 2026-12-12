/*
 * caf_crypto_helper.cpp: CAF (Coredump Archive Format) encryption, decryption,
 * MAC verification via SceVshBridge syscalls, and filename path helpers.
 */
#include "corefile_uploader.h"

#include <std/string.h>

using namespace paf;

#define CREPO_ERR_INVALID_ARG	((int)0x80010016)
#define CREPO_ERR_NO_MEMORY	((int)0x8001000C)

extern "C" {
int vshCoredumpCafInit(void);
int vshCoredumpCafFinal(void);
int vshCoredumpCafContextCreate(void);
int vshCoredumpCafContextDestroy(int ctx);
int vshCoredumpCafHeaderInit(int ctx, uint32_t keySelect);
int vshCoredumpCafHeaderTransform(int ctx, const void *data, size_t size);
int vshCoredumpCafHeaderFinal(int ctx, void *digest, size_t size);
int vshCoredumpCafSegmentInit(int ctx, int keySelect, int mode, int cipherMode, const void *iv,
			      size_t ivSize);
int vshCoredumpCafSegmentTransform(int ctx, const void *src, void *dst, size_t size);
int vshCoredumpCafSegmentFinal(int ctx, void *digest, size_t size);
}

CafCryptoHelper::CafCryptoHelper()
{
	vshCoredumpCafInit();
}

CafCryptoHelper::~CafCryptoHelper()
{
	vshCoredumpCafFinal();
}

int CafCryptoHelper::EncryptBuffer(common::SharedPtr<Buffer> src,
				   common::SharedPtr<Buffer> dst,
				   int cipherMode, const void *iv)
{
	if ((src->GetSize() & 1) != 0)
		return CREPO_ERR_INVALID_ARG;
	if (dst->GetSize() < src->GetSize())
		return CREPO_ERR_INVALID_ARG;

	int ctx = vshCoredumpCafContextCreate();
	if (ctx < 0)
		return ctx;

	int ret = vshCoredumpCafSegmentInit(ctx, 2, 1, cipherMode, iv, 16);
	if (ret != 0) {
		vshCoredumpCafContextDestroy(ctx);
		return ret;
	}

	size_t total = src->GetSize();
	size_t pos = 0;
	const uint8_t *inBase = static_cast<const uint8_t *>(src->GetAddr());
	uint8_t *outBase = static_cast<uint8_t *>(dst->GetAddr());

	while (pos < total) {
		size_t chunk = total - pos;
		if (chunk > 0x400)
			chunk = 0x400;
		ret = vshCoredumpCafSegmentTransform(ctx, inBase + pos, outBase + pos, chunk);
		if (ret != 0) {
			vshCoredumpCafContextDestroy(ctx);
			return ret;
		}
		pos += chunk;
	}

	uint8_t digest[32];
	ret = vshCoredumpCafSegmentFinal(ctx, digest, sizeof(digest));
	vshCoredumpCafContextDestroy(ctx);
	return ret;
}

int CafCryptoHelper::BuildSingleSegmentCaf(common::SharedPtr<Buffer> plain,
					   common::SharedPtr<Buffer> *outCaf,
					   uint32_t keySelect, int cipherMode, const void *iv)
{
	if ((plain->GetSize() & 1) != 0)
		return CREPO_ERR_INVALID_ARG;

	size_t plainSize = plain->GetSize();
	size_t totalSize = plainSize + 192;
	common::SharedPtr<MallocBuffer> cafBuf = MallocBuffer::Allocate(totalSize);
	if (cafBuf->GetAddr() == NULL)
		return CREPO_ERR_NO_MEMORY;

	int ctx = vshCoredumpCafContextCreate();
	if (ctx < 0)
		return ctx;

	CafSegmentHash segHash;
	sce_paf_memset(&segHash, 0, sizeof(segHash));

	int ret = vshCoredumpCafSegmentInit(ctx, (int)keySelect, 1, cipherMode, iv, 16);
	if (ret != 0) {
		vshCoredumpCafContextDestroy(ctx);
		return ret;
	}

	const uint8_t *srcPtr = static_cast<const uint8_t *>(plain->GetAddr());
	uint8_t *dstPtr = static_cast<uint8_t *>(cafBuf->GetAddr()) + 192;
	size_t pos = 0;
	while (pos < plainSize) {
		size_t chunk = plainSize - pos;
		if (chunk > 0x400)
			chunk = 0x400;
		ret = vshCoredumpCafSegmentTransform(ctx, srcPtr, dstPtr, chunk);
		if (ret != 0) {
			vshCoredumpCafContextDestroy(ctx);
			return ret;
		}
		pos += chunk;
		srcPtr += chunk;
		dstPtr += chunk;
	}

	ret = vshCoredumpCafSegmentFinal(ctx, segHash.digest, sizeof(segHash.digest));
	if (ret != 0) {
		vshCoredumpCafContextDestroy(ctx);
		return ret;
	}

	ret = vshCoredumpCafHeaderInit(ctx, keySelect);
	if (ret != 0) {
		vshCoredumpCafContextDestroy(ctx);
		return ret;
	}

	uint8_t *hdrBase = static_cast<uint8_t *>(cafBuf->GetAddr());

	CafHeader hdr;
	sce_paf_memset(&hdr, 0, sizeof(hdr));
	hdr.magic = 0x5343454341460000ULL;
	hdr.version = 2;
	hdr.keySelect = keySelect;
	hdr.segmentCount = 1;
	hdr.headerSize = 192;
	hdr.totalDataSize = plainSize;
	sce_paf_memcpy(hdrBase, &hdr, sizeof(hdr));

	ret = vshCoredumpCafHeaderTransform(ctx, &hdr, sizeof(hdr));
	if (ret != 0) {
		vshCoredumpCafContextDestroy(ctx);
		return ret;
	}

	CafSegmentInfo segInfo;
	sce_paf_memset(&segInfo, 0, sizeof(segInfo));
	segInfo.index = 0;
	segInfo.offset = 192;
	segInfo.size = plainSize;
	segInfo.flags = 1;
	segInfo.cipherMode = (uint64_t)(uint32_t)cipherMode;
	sce_paf_memcpy(segInfo.iv, iv, 16);
	sce_paf_memcpy(hdrBase + 48, &segInfo, sizeof(segInfo));

	ret = vshCoredumpCafHeaderTransform(ctx, &segInfo, sizeof(segInfo));
	if (ret != 0) {
		vshCoredumpCafContextDestroy(ctx);
		return ret;
	}

	sce_paf_memcpy(hdrBase + 112, &segHash, sizeof(segHash));
	ret = vshCoredumpCafHeaderTransform(ctx, &segHash, sizeof(segHash));
	if (ret != 0) {
		vshCoredumpCafContextDestroy(ctx);
		return ret;
	}

	uint8_t headerMac[32];
	sce_paf_memset(headerMac, 0, sizeof(headerMac));
	ret = vshCoredumpCafHeaderFinal(ctx, headerMac, sizeof(headerMac));
	if (ret != 0) {
		vshCoredumpCafContextDestroy(ctx);
		return ret;
	}

	sce_paf_memcpy(hdrBase + 160, headerMac, sizeof(headerMac));
	*outCaf = cafBuf;
	vshCoredumpCafContextDestroy(ctx);
	return 0;
}

int CafCryptoHelper::DecryptSegmentCore(common::SharedPtr<Buffer> src,
					common::SharedPtr<Buffer> dst,
					int keySelect, int cipherMode, const void *iv,
					bool verifyDigest, const void *expectedDigest)
{
	if ((src->GetSize() & 1) != 0)
		return CREPO_ERR_INVALID_ARG;
	if (dst->GetSize() < src->GetSize())
		return CREPO_ERR_INVALID_ARG;

	int ctx = vshCoredumpCafContextCreate();
	if (ctx < 0)
		return ctx;

	int ret = vshCoredumpCafSegmentInit(ctx, keySelect, 2, cipherMode, iv, 16);
	if (ret != 0) {
		vshCoredumpCafContextDestroy(ctx);
		return ret;
	}

	size_t total = src->GetSize();
	size_t pos = 0;
	const uint8_t *inBase = static_cast<const uint8_t *>(src->GetAddr());
	uint8_t *outBase = static_cast<uint8_t *>(dst->GetAddr());

	while (pos < total) {
		size_t chunk = total - pos;
		if (chunk > 0x400)
			chunk = 0x400;
		ret = vshCoredumpCafSegmentTransform(ctx, inBase + pos, outBase + pos, chunk);
		if (ret != 0) {
			vshCoredumpCafContextDestroy(ctx);
			return ret;
		}
		pos += chunk;
	}

	uint8_t digest[32];
	ret = vshCoredumpCafSegmentFinal(ctx, digest, sizeof(digest));
	if (ret != 0) {
		vshCoredumpCafContextDestroy(ctx);
		return ret;
	}

	if (verifyDigest && sce_paf_memcmp(digest, expectedDigest, sizeof(digest)) != 0) {
		vshCoredumpCafContextDestroy(ctx);
		return CREPO_ERR_INVALID_ARG;
	}

	vshCoredumpCafContextDestroy(ctx);
	return 0;
}

int CafCryptoHelper::DecryptBuffer(common::SharedPtr<Buffer> src,
				   common::SharedPtr<Buffer> dst,
				   int keySelect, int cipherMode, const void *iv)
{
	uint8_t unusedDigest[32];
	return DecryptSegmentCore(src, dst, keySelect, cipherMode, iv, false, unusedDigest);
}

int CafCryptoHelper::DecryptAndVerifySegment(common::SharedPtr<Buffer> src,
					     common::SharedPtr<Buffer> dst,
					     int keySelect, int cipherMode, const void *iv,
					     const void *expectedDigest)
{
	return DecryptSegmentCore(src, dst, keySelect, cipherMode, iv, true, expectedDigest);
}

__attribute__((noinline)) int CafCryptoHelper::VerifyHeader1(const CafHeader *header, const CafSegmentInfo *seg0,
				   const CafSegmentHash *hash0, const void *expectedMac)
{
	int ctx = vshCoredumpCafContextCreate();
	if (ctx < 0)
		return ctx;

	int ret = vshCoredumpCafHeaderInit(ctx, (uint32_t)header->keySelect);
	if (ret == 0)
		ret = vshCoredumpCafHeaderTransform(ctx, header, sizeof(*header));
	if (ret == 0)
		ret = vshCoredumpCafHeaderTransform(ctx, seg0, sizeof(*seg0));
	if (ret == 0)
		ret = vshCoredumpCafHeaderTransform(ctx, hash0, sizeof(*hash0));

	uint8_t mac[32];
	if (ret == 0)
		ret = vshCoredumpCafHeaderFinal(ctx, mac, sizeof(mac));
	if (ret == 0 && sce_paf_memcmp(mac, expectedMac, sizeof(mac)) != 0)
		ret = CREPO_ERR_INVALID_ARG;

	vshCoredumpCafContextDestroy(ctx);
	return ret;
}

int CafCryptoHelper::ParseHeader1(common::SharedPtr<Buffer> buf,
				  CafHeader *header, CafSegmentInfo *seg0,
				  CafSegmentHash *hash0)
{
	if (buf->GetSize() < 192)
		return CREPO_ERR_INVALID_ARG;

	const uint8_t *base = static_cast<const uint8_t *>(buf->GetAddr());
	uint8_t mac[32];
	sce_paf_memcpy(header, base, 48);
	sce_paf_memcpy(seg0, base + 48, 64);
	sce_paf_memcpy(hash0, base + 112, 48);
	sce_paf_memcpy(mac, base + 160, 32);
	return VerifyHeader1(header, seg0, hash0, mac);
}

int CafCryptoHelper::VerifyHeader2(const CafHeader *header, const CafSegmentInfo *seg0,
				   const CafSegmentInfo *seg1, const CafSegmentHash *hash0,
				   const CafSegmentHash *hash1, const void *expectedMac)
{
	int ctx = vshCoredumpCafContextCreate();
	if (ctx < 0)
		return ctx;

	int ret = vshCoredumpCafHeaderInit(ctx, (uint32_t)header->keySelect);
	if (ret == 0)
		ret = vshCoredumpCafHeaderTransform(ctx, header, sizeof(*header));
	if (ret == 0)
		ret = vshCoredumpCafHeaderTransform(ctx, seg0, sizeof(*seg0));
	if (ret == 0)
		ret = vshCoredumpCafHeaderTransform(ctx, seg1, sizeof(*seg1));
	if (ret == 0)
		ret = vshCoredumpCafHeaderTransform(ctx, hash0, sizeof(*hash0));
	if (ret == 0)
		ret = vshCoredumpCafHeaderTransform(ctx, hash1, sizeof(*hash1));

	uint8_t mac[32];
	if (ret == 0)
		ret = vshCoredumpCafHeaderFinal(ctx, mac, sizeof(mac));
	if (ret == 0 && sce_paf_memcmp(mac, expectedMac, sizeof(mac)) != 0)
		ret = CREPO_ERR_INVALID_ARG;

	vshCoredumpCafContextDestroy(ctx);
	return ret;
}

int CafCryptoHelper::ParseHeader2(common::SharedPtr<Buffer> buf,
				  CafHeader *header, CafSegmentInfo *seg0,
				  CafSegmentHash *hash0, CafSegmentInfo *seg1,
				  CafSegmentHash *hash1)
{
	if (buf->GetSize() < 304)
		return CREPO_ERR_INVALID_ARG;

	const uint8_t *base = static_cast<const uint8_t *>(buf->GetAddr());
	uint8_t mac[32];
	sce_paf_memcpy(header, base, 48);
	sce_paf_memcpy(seg0, base + 48, 64);
	sce_paf_memcpy(seg1, base + 112, 64);
	sce_paf_memcpy(hash0, base + 176, 48);
	sce_paf_memcpy(hash1, base + 224, 48);
	sce_paf_memcpy(mac, base + 272, 32);
	return VerifyHeader2(header, seg0, seg1, hash0, hash1, mac);
}

namespace PathUtil {

int ExtractFileName(const string &path, string &outName)
{
	size_t pos = path.rfind('/');
	if (pos == string::npos) {
		pos = path.rfind(':');
		if (pos == string::npos) {
			outName = path;
			return 0;
		}
	}
	outName = path.substr(pos + 1, string::npos);
	return 0;
}

int ReplaceExtension(const string &name, const string &newExt, string &outName)
{
	size_t dotPos = name.rfind('.');
	if (dotPos == string::npos)
		return CREPO_ERR_INVALID_ARG;

	outName = name;
	outName.replace(dotPos, name.length() - dotPos + 1, newExt);
	return 0;
}

} /* namespace PathUtil */
