#include "CharsetConverter.h"
#include "CharsetCodecBase.h"
#include "CharsetCodecs.h"
#include "ISO2022JPEncoder.h"
#include "UTF8Encoder.h"
#include "ByteArrayInputStream.h"
#include "ByteArrayOutputStream.h"
#include "ImapUtf7Decoder.h"
#include "StringBase.h"
#include "../IbisMailEngine/PRXMain.h"
#include <stddef.h>

/* the character sets a codec converts to */
#define CHARSET_UTF8		1
#define CHARSET_UTF16BE		3
#define CHARSET_UTF16LE		4
#define CHARSET_ISO2022JP	5
#define CHARSET_SHIFT_JIS	6
#define CHARSET_ISO8859_1	13

CharsetConverter::CharsetConverter(IbisInputStream *stream, int sourceCharset)
	: m_sourceCharset(sourceCharset), m_targetCharset(0), m_stream(stream), m_codec(NULL)
{
}

CharsetCodecBase *CharsetConverter::CreateCodec(int targetCharset)
{
	switch (targetCharset) {
	case CHARSET_UTF8:
		return new UTF8Encoder();
	case CHARSET_UTF16LE:
		return new Utf16Codec();
	case CHARSET_SHIFT_JIS:
		return new ShiftJisCodec();
	case CHARSET_ISO2022JP:
		return new ISO2022JPEncoder();
	case CHARSET_ISO8859_1:
		return new Iso8859_1Codec();
	default:
		return NULL;
	}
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

IbisInputStream *CharsetConverter::GetInputStream(int targetCharset)
{
	if (!m_stream)
		return NULL;
	m_targetCharset = targetCharset;
	m_codec = CreateCodec(targetCharset);
	if (!m_codec)
		return NULL;
	m_codec->SetSourceCharset(m_sourceCharset);
	return new CharsetCodecInputStream(m_stream, m_codec);
}

StringBase *CharsetConverter::DecodeImapUtf7(const char *text, int length)
{
	ByteArrayInputStream *byteStream;
	ImapUtf7Decoder *decoder;
	IbisInputStream *utf16Stream;
	CharsetConverter *converter;
	IbisInputStream *utf8Stream;
	ByteArrayOutputStream *output;
	StringBase *decoded;
	StringBase *result;
	StringBase *name;
	char buf[16];
	int readLen;

	if (!text)
		return NULL;
	if (length < 0)
		length = email_strlen(text);

	byteStream = new ByteArrayInputStream(text, 0, length, false);
	decoder = new ImapUtf7Decoder(byteStream);
	utf16Stream = decoder->GetInputStream();
	converter = new CharsetConverter(utf16Stream, CHARSET_UTF16BE);
	utf8Stream = converter->GetInputStream(CHARSET_UTF8);
	output = new ByteArrayOutputStream();
	do {
		readLen = utf8Stream->Read(buf, 0, sizeof(buf));
		if (readLen > 0)
			output->Write(buf, 0, readLen);
	} while (readLen > 0);

	/* a quoted name keeps its escaped quotes */
	decoded = new StringBase(output->GetBuffer(), -1);
	result = new StringBase();
	if (decoded->IndexOf("\\\"", 0) >= 0) {
		StringBase *unescaped = decoded->Replace("\\\"", "\"");
		delete result;
		result = unescaped;
	} else {
		delete result;
		result = decoded;
		decoded = NULL;
	}

	utf8Stream->Close();
	converter->ReleaseCodec();
	utf16Stream->Close();
	decoder->Reset();
	byteStream->Close();

	name = new StringBase(result->GetString(), -1);
	delete result;
	delete decoded;
	delete output;
	delete utf8Stream;
	delete converter;
	delete utf16Stream;
	delete decoder;
	delete byteStream;
	return name;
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
