/*
 * TextEncodingConverter shared by audio promoters.
 */
#include "music_promoter_common.h"
#include <std/string.h>
#include <common/encoded_string.h>

namespace metagen {

TextEncodingConverter::TextEncodingConverter()
{
}

TextEncodingConverter::~TextEncodingConverter()
{
}

int TextEncodingConverter::Utf16ToUtf8(uint8_t *buf, uint32_t byteLen, uint32_t mode,
				       paf::string *outStr)
{
	if (buf == NULL || byteLen == 0)
		return 0;

	uint32_t offset = 0;
	uint32_t len = byteLen;
	if (mode == 3 || mode == 2) {
		if (byteLen == 1)
			return 1;
		offset = 2;
		len = byteLen - 2;
	}

	if (mode == 2 || mode == 4) {
		for (uint32_t i = 0; i < byteLen; i++) {
			if ((i & 1) == 0) {
				uint8_t tmp = buf[i];
				buf[i] = buf[i + 1];
				buf[i + 1] = tmp;
			}
		}
	}

	paf::wstring wide(reinterpret_cast<const wchar_t *>(buf + offset), len >> 1);
	paf::common::EncodedString enc;
	ScePafMisc_7709D1B2(&enc, wide, paf::common::EncodedString::Encoding_Utf16);
	const char *utf8 = ScePafMisc_A7C6AF5C(&enc);
	*outStr = utf8;
	ScePafMisc_B45A7521(&enc);
	return 0;
}

int TextEncodingConverter::SjisToUtf8(const paf::string *src, paf::string *dst)
{
	if (src->empty()) {
		*dst = *src;
		return 1;
	}

	paf::common::SjisString sjis;
	ScePafMisc_49706ED5(&sjis, *src);
	const wchar_t *wide = ScePafMisc_C3E27C0A(&sjis);

	paf::common::EncodedString enc;
	ScePafMisc_DCBA2BD4(&enc, wide, paf::common::EncodedString::Encoding_Utf16);
	const char *utf8 = ScePafMisc_A7C6AF5C(&enc);
	*dst = utf8;

	ScePafMisc_B45A7521(&enc);
	ScePafMisc_AD3D3047(&sjis);
	return 0;
}

int TextEncodingConverter::ConvertMusicPath(paf::string *path, int32_t mode)
{
	const char *dstPrefix = "music0:/";
	const char *srcPrefix = "ux0:/music/";
	if (mode == 1) {
		srcPrefix = "music0:/";
		dstPrefix = "ux0:/music/";
	}

	paf::string orig(*path);
	if (orig.find(dstPrefix, 0, sce_paf_strlen(dstPrefix)) == 0)
		return 0;

	if (orig.find(srcPrefix, 0, sce_paf_strlen(srcPrefix)) != 0)
		return -1;

	path->clear();
	*path = dstPrefix;
	path->append(orig.substr(sce_paf_strlen(srcPrefix), paf::string::npos));
	return 0;
}

int TextEncodingConverter::ConvertPathToUx0(paf::string *path)
{
	return ConvertMusicPath(path, 1);
}

} /* namespace metagen */
