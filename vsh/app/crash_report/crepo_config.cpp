/*
 * crepo_config.cpp: Encrypted CDN/RCR hostname resolver, server config.xml filter,
 * and CrashSummary serialization/hex encoding.
 */
#include "corefile_uploader.h"

#include <std/string.h>

using namespace paf;

#define CREPO_ERR_INVALID_ARG	((int)0x80010016)
#define CREPO_ERR_NO_MEMORY	((int)0x8001000C)

static const uint8_t kCdnBlobFallback[64] = {
	0x70, 0xdd, 0xf0, 0x45, 0x27, 0xa9, 0x02, 0xd5,
	0x20, 0x5b, 0x6e, 0x17, 0x52, 0xc2, 0xee, 0xf2,
	0x0c, 0x7a, 0xfd, 0x56, 0x4a, 0x8a, 0xd3, 0x49,
	0x38, 0x6f, 0xd7, 0xff, 0x54, 0x6b, 0x1d, 0x90,
	0x29, 0x3a, 0x7a, 0x0e, 0x44, 0x90, 0x17, 0x85,
	0x7a, 0x19, 0xeb, 0xbd, 0xb5, 0x9f, 0x8b, 0x2b,
	0xba, 0x28, 0x9c, 0x6a, 0xed, 0x7e, 0x1f, 0x07,
	0x39, 0x75, 0xa7, 0x81, 0x9d, 0x51, 0xfb, 0x99
};

static const uint8_t kRcrBlobFallback[64] = {
	0xb5, 0x3c, 0x1d, 0x60, 0x07, 0x41, 0xf7, 0xb0,
	0x61, 0xcd, 0xbb, 0xc8, 0x3d, 0xa8, 0x18, 0x45,
	0x01, 0xa5, 0x8a, 0x7e, 0x8a, 0x48, 0x01, 0x4c,
	0x38, 0x1d, 0x45, 0x89, 0x48, 0x25, 0x95, 0x29,
	0x4f, 0xcc, 0x6b, 0x36, 0x48, 0x4f, 0x88, 0xb4,
	0xfc, 0xdf, 0x74, 0x4a, 0xd2, 0x98, 0xad, 0x7b,
	0xf6, 0x8c, 0x6c, 0x2b, 0xfe, 0x6a, 0x1b, 0x88,
	0x99, 0x67, 0xb6, 0x23, 0xb4, 0xab, 0xa6, 0xc8
};

static const uint8_t kCdnBlobPrimary[64] = {
	0x0d, 0xd5, 0x7c, 0x45, 0x3f, 0x0f, 0x52, 0x49,
	0x3c, 0xaa, 0x1c, 0x3e, 0x11, 0x14, 0x21, 0x86,
	0x0d, 0x42, 0x83, 0xfa, 0xb7, 0xd6, 0xd1, 0x25,
	0x91, 0x87, 0x09, 0x39, 0xce, 0x3b, 0x69, 0xfb,
	0x02, 0x45, 0x6a, 0xad, 0xfe, 0x5f, 0xb2, 0xb4,
	0x93, 0x85, 0x44, 0xb2, 0x4c, 0x1f, 0x48, 0x96,
	0xe1, 0x7b, 0x19, 0xab, 0x78, 0x90, 0x66, 0x2c,
	0x6f, 0x66, 0x2f, 0x16, 0x98, 0xe7, 0x27, 0xa5
};

static const uint8_t kRcrBlobPrimary[64] = {
	0xba, 0x4a, 0xde, 0xad, 0xfb, 0xf9, 0x70, 0xec,
	0xbe, 0xd7, 0x9c, 0xad, 0xd3, 0x1e, 0x0b, 0xa1,
	0x14, 0xb6, 0x95, 0xa9, 0xdd, 0x73, 0x3b, 0x2b,
	0x4c, 0xf7, 0x94, 0x07, 0xcb, 0xaa, 0x0b, 0x9c,
	0xd6, 0x4e, 0x1e, 0x1f, 0x6b, 0x33, 0x27, 0xf8,
	0x2f, 0x63, 0x7a, 0x81, 0x21, 0x15, 0xf4, 0xb2,
	0x0a, 0x07, 0xe7, 0x69, 0xa0, 0xaa, 0x65, 0x04,
	0x79, 0x4b, 0xa3, 0x06, 0x2d, 0x6d, 0xd2, 0x7c
};

static const uint8_t kHostnameIvFallback[16] = {
	0x16, 0x81, 0x90, 0xee, 0x1c, 0xdf, 0x89, 0x2f,
	0xdf, 0x6d, 0xed, 0xf9, 0x1d, 0xdf, 0x88, 0x15
};

static const uint8_t kHostnameIvPrimary[16] = {
	0xb7, 0x34, 0xba, 0x73, 0x67, 0x1e, 0xfb, 0x36,
	0xc6, 0xd7, 0x6b, 0xd1, 0x1b, 0x02, 0x9f, 0xbc
};

static const char kCdnMagic[16] = {
	'S','C','E','_','C','D','N','_','h','o','s','t','n','a','m','e'
};

static const char kRcrMagic[16] = {
	'S','C','E','_','R','C','R','_','h','o','s','t','n','a','m','e'
};

static inline string ExtractNullTerminatedString(const char *data, size_t maxLen)
{
	string raw(data, maxLen);
	size_t nulPos = raw.find('\0');
	return raw.substr(0, nulPos);
}

int HostnameResolver::ResolveCdnHostname(CafCryptoHelper *crypto, string *outHostname)
{
	common::SharedPtr<MallocBuffer> buf = MallocBuffer::Allocate(64);
	sce_paf_memcpy(buf->GetAddr(), kCdnBlobPrimary, 64);

	int ret = crypto->DecryptBuffer(buf, buf, 3, 2, kHostnameIvPrimary);
	if (ret != 0)
		return ret;

	if (sce_paf_memcmp(kCdnMagic, buf->GetAddr(), 16) != 0) {
		sce_paf_memcpy(buf->GetAddr(), kCdnBlobFallback, 64);
		ret = crypto->DecryptBuffer(buf, buf, 3, 2, kHostnameIvFallback);
		if (ret != 0)
			return ret;
		if (sce_paf_memcmp(kCdnMagic, buf->GetAddr(), 16) != 0)
			return CREPO_ERR_INVALID_ARG;
	}

	const char *hostData = static_cast<const char *>(buf->GetAddr()) + 16;
	*outHostname = ExtractNullTerminatedString(hostData, 48);
	return 0;
}

int HostnameResolver::ResolveRcrHostname(CafCryptoHelper *crypto, string *outHostname)
{
	common::SharedPtr<MallocBuffer> buf = MallocBuffer::Allocate(64);
	sce_paf_memcpy(buf->GetAddr(), kRcrBlobPrimary, 64);

	int ret = crypto->DecryptBuffer(buf, buf, 3, 2, kHostnameIvPrimary);
	if (ret != 0)
		return ret;

	if (sce_paf_memcmp(kRcrMagic, buf->GetAddr(), 16) != 0) {
		sce_paf_memcpy(buf->GetAddr(), kRcrBlobFallback, 64);
		ret = crypto->DecryptBuffer(buf, buf, 3, 2, kHostnameIvFallback);
		if (ret != 0)
			return ret;
		if (sce_paf_memcmp(kRcrMagic, buf->GetAddr(), 16) != 0)
			return CREPO_ERR_INVALID_ARG;
	}

	const char *hostData = static_cast<const char *>(buf->GetAddr()) + 16;
	*outHostname = ExtractNullTerminatedString(hostData, buf->GetSize() - 16);
	return 0;
}

struct ConfigFilterHeader {
	uint32_t version;
	char titleId[16];
	uint32_t minFwVersion;
	uint32_t minAppVersion;
};

struct ConfigFilterRule {
	uint32_t exceptionType;
	uint64_t crashOffset;
	uint8_t moduleDigest[20];
	uint32_t extraFlags;
};

int ConfigFilter::ShouldSkipUpload(common::SharedPtr<Buffer> configBuf,
				   CafCryptoHelper *crypto, const CrashSummary &summary,
				   const string &titleId)
{
	CafHeader hdr;
	CafSegmentInfo seg0;
	CafSegmentHash hash0;

	int ret = crypto->ParseHeader1(configBuf, &hdr, &seg0, &hash0);
	if (ret != 0)
		return ret;

	if (seg0.offset + seg0.size > configBuf->GetSize())
		return CREPO_ERR_INVALID_ARG;

	common::SharedPtr<MallocBuffer> plainBuf = MallocBuffer::Allocate(configBuf->GetSize());
	if (plainBuf->GetAddr() == NULL)
		return CREPO_ERR_NO_MEMORY;

	const uint8_t *segPtr = static_cast<const uint8_t *>(configBuf->GetAddr()) +
				(size_t)seg0.offset;
	common::SharedPtr<const Buffer> constCfg(configBuf);
	common::SharedPtr<Buffer> segView = SubConstBuffer::Create(
		segPtr, (size_t)seg0.size, constCfg);

	ret = crypto->DecryptAndVerifySegment(segView, plainBuf, (int)hdr.keySelect,
					      (int)seg0.cipherMode, seg0.iv, hash0.digest);
	if (ret != 0)
		return ret;

	if (plainBuf->GetSize() < sizeof(ConfigFilterHeader))
		return CREPO_ERR_INVALID_ARG;

	ConfigFilterHeader cfgHdr;
	sce_paf_memcpy(&cfgHdr, plainBuf->GetAddr(), sizeof(cfgHdr));
	if (cfgHdr.version != 1)
		return CREPO_ERR_INVALID_ARG;
	if (sce_paf_memcmp(cfgHdr.titleId, titleId.c_str(), 10) != 0)
		return CREPO_ERR_INVALID_ARG;

	if (cfgHdr.minFwVersion > summary.m_fwVersion)
		return 1;
	if (cfgHdr.minAppVersion > summary.m_appVersion)
		return 1;

	const uint8_t *base = static_cast<const uint8_t *>(plainBuf->GetAddr());
	const uint8_t *end = base + plainBuf->GetSize();
	const uint8_t *cursor = base + sizeof(ConfigFilterHeader);

	for (uint32_t i = 0; i < 128; ++i) {
		if (cursor > end - 4)
			break;

		uint32_t excType = 0;
		sce_paf_memcpy(&excType, cursor, sizeof(excType));
		if (excType == 0)
			break;

		if (cursor > end - 36)
			return CREPO_ERR_INVALID_ARG;

		const uint32_t *words = reinterpret_cast<const uint32_t *>(cursor);
		uint64_t ruleOffset = 0;
		sce_paf_memcpy(&ruleOffset, cursor + 4, sizeof(ruleOffset));

		if (words[0] == summary.m_stopReason &&
		    ruleOffset == summary.m_pc &&
		    sce_paf_memcmp(cursor + 12, summary.m_pcModuleFingerprint, 4) == 0 &&
		    words[8] == summary.m_extraFlags) {
			return 1;
		}

		cursor += 36;
	}

	return 0;
}

CrashSummary::CrashSummary()
	: m_magic(0), m_version(0), m_fwVersion(0), m_appVersion(0),
	  m_stopReason(0), m_pc(0), m_lr(0), m_extraFlags(0)
{
	sce_paf_memset(m_pcModuleFingerprint, 0, sizeof(m_pcModuleFingerprint));
	sce_paf_memset(m_lrModuleFingerprint, 0, sizeof(m_lrModuleFingerprint));
}

int CrashSummary::DecryptFromBuffer(common::SharedPtr<Buffer> encrypted,
				    CafCryptoHelper *crypto, int keySelect, int cipherMode,
				    const void *iv, const void *expectedDigest)
{
	common::SharedPtr<MallocBuffer> plain = MallocBuffer::Allocate(encrypted->GetSize());
	if (plain->GetAddr() == NULL)
		return CREPO_ERR_NO_MEMORY;

	int ret = crypto->DecryptAndVerifySegment(encrypted, plain, keySelect, cipherMode,
						  iv, expectedDigest);
	if (ret != 0)
		return ret;

	const uint8_t *p = static_cast<const uint8_t *>(plain->GetAddr());
	sce_paf_memcpy(&m_magic, p + 0, 4);
	sce_paf_memcpy(&m_version, p + 4, 4);
	sce_paf_memcpy(&m_fwVersion, p + 8, 4);
	sce_paf_memcpy(&m_appVersion, p + 12, 4);
	sce_paf_memcpy(&m_stopReason, p + 16, 4);
	sce_paf_memcpy(&m_pc, p + 20, 8);
	sce_paf_memcpy(&m_lr, p + 28, 8);
	sce_paf_memcpy(m_pcModuleFingerprint, p + 36, 20);
	sce_paf_memcpy(m_lrModuleFingerprint, p + 56, 20);
	return 0;
}

static string BufferToHexLower(common::SharedPtr<Buffer> buf)
{
	string hex;
	const uint8_t *bytes = static_cast<const uint8_t *>(buf->GetAddr());
	int len = (int)buf->GetSize();

	for (int i = 0; i < len; ++i) {
		uint8_t hi = (uint8_t)(bytes[i] >> 4);
		uint8_t lo = (uint8_t)(bytes[i] & 0xF);
		char cHi = (hi < 10) ? (char)('0' + hi) : (char)('a' + hi - 10);
		char cLo = (lo < 10) ? (char)('0' + lo) : (char)('a' + lo - 10);
		hex.append(1, cHi);
		hex.append(1, cLo);
	}
	return hex;
}

int CrashSummary::EncodeQueryParam(CafCryptoHelper *crypto, int cipherMode, const void *iv,
				   string *outHex)
{
	m_magic = 0x43445050u; /* "PPDC" */
	m_version = 1;

	common::SharedPtr<MallocBuffer> raw = MallocBuffer::Allocate(96);
	if (raw->GetAddr() == NULL)
		return CREPO_ERR_NO_MEMORY;

	uint8_t *p = static_cast<uint8_t *>(raw->GetAddr());
	sce_paf_memcpy(p + 0, iv, 16);
	sce_paf_memcpy(p + 16, &m_magic, 4);
	sce_paf_memcpy(p + 20, &m_version, 4);
	sce_paf_memcpy(p + 24, &m_fwVersion, 4);
	sce_paf_memcpy(p + 28, &m_appVersion, 4);
	sce_paf_memcpy(p + 32, &m_stopReason, 4);
	sce_paf_memcpy(p + 36, &m_pc, 8);
	sce_paf_memcpy(p + 44, &m_lr, 8);
	sce_paf_memcpy(p + 52, m_pcModuleFingerprint, 20);
	sce_paf_memcpy(p + 72, m_lrModuleFingerprint, 20);

	common::SharedPtr<Buffer> payloadView = SubBuffer::Create(p + 16, raw->GetSize() - 16, raw);
	int ret = crypto->EncryptBuffer(payloadView, payloadView, cipherMode, iv);
	if (ret != 0)
		return ret;

	*outHex = BufferToHexLower(raw);
	return 0;
}
