#include "CharsetConverter.h"
#include "CharsetCodecBase.h"
#include "StringBase.h"
#include <stddef.h>

CharsetConverter::CharsetConverter(IbisInputStream *stream, int sourceCharset)
	: m_sourceCharset(sourceCharset), m_targetCharset(0), m_stream(stream), m_codec(NULL)
{
}

void CharsetConverter::ReleaseCodec()
{
	if (m_codec) {
		delete m_codec;
		m_codec = NULL;
	}
}

CharsetConverter::~CharsetConverter()
{
	ReleaseCodec();
}

const char *CharsetConverter::GetCharsetName(int charset)
{
	switch (charset) {
	case 1:
		return "UTF-8";
	case 5:
		return "ISO-2022-JP";
	default:
		return "ISO-8859-1";
	}
}

int CharsetConverter::GetCharsetId(const char *name)
{
	if (!name)
		return 0;

	struct CharsetAlias {
		int id;
		const char *name;
	};
	CharsetAlias aliases[] = {
		{1, "UTF-8"}, {6, "SHIFT_JIS"}, {5, "ISO-2022-JP"}, {8, "EUC-JP"},
		{9, "EUC-KR"}, {9, "KS_C_5601-1987"}, {10, "EUC-CN"}, {10, "GB2312"},
		{13, "ISO-8859-1"}, {13, "LATIN-1"},
		{14, "ISO-8859-2"}, {14, "LATIN-2"},
		{15, "ISO-8859-3"}, {15, "LATIN-3"},
		{16, "ISO-8859-4"}, {16, "LATIN-4"},
		{17, "ISO-8859-5"}, {18, "ISO-8859-6"}, {19, "ISO-8859-7"},
		{20, "ISO-8859-8"}, {20, "ISO-8859-8-I"},
		{21, "ISO-8859-9"}, {21, "LATIN-5"},
		{22, "ISO-8859-10"}, {22, "LATIN-6"},
		{23, "ISO-8859-13"}, {23, "LATIN-7"},
		{24, "ISO-8859-14"}, {24, "LATIN-8"},
		{25, "ISO-8859-15"}, {25, "LATIN-9"},
		{26, "ISO-8859-16"}, {26, "LATIN-10"},
		{27, "CP1250"}, {27, "WINDOWS-1250"},
		{28, "CP1251"}, {28, "WINDOWS-1251"},
		{29, "CP1252"}, {29, "WINDOWS-1252"},
		{30, "CP1253"}, {30, "WINDOWS-1253"},
		{31, "CP1254"}, {31, "WINDOWS-1254"},
		{32, "CP1255"}, {32, "WINDOWS-1255"},
		{33, "CP1256"}, {33, "WINDOWS-1256"},
		{34, "KOI8-R"}, {11, "BIG5"}, {35, "GB18030"}
	};

	StringBase *input = new StringBase(name);
	StringBase *upper = input->ToUpperCase();
	delete input;
	for (int i = 0; i < sizeof(aliases) / sizeof(aliases[0]); ++i) {
		if (upper->Equals(aliases[i].name)) {
			int id = aliases[i].id;
			delete upper;
			return id;
		}
	}
	delete upper;
	return 0;
}

int CharsetConverter::GetCharsetId(const StringBase *name)
{
	return name ? GetCharsetId(name->GetString()) : 0;
}
