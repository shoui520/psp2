#include "CharsetCodecBase.h"

bool CharsetCodecBase::s_cesInitialized = false;
SceCesMbcsUcsContext CharsetCodecBase::s_sjisContext;
SceCesJisUcsProfile CharsetCodecBase::s_sjisProfile;
const SceCesJisUcsProfile *CharsetCodecBase::s_sjisProfilePtr = NULL;
SceCesMbcsUcsContext CharsetCodecBase::s_eucJpContext;
SceCesJisUcsProfile CharsetCodecBase::s_eucJpProfile;
const SceCesJisUcsProfile *CharsetCodecBase::s_eucJpProfilePtr = NULL;
SceCesMbcsUcsContext CharsetCodecBase::s_eucKrContext;
SceCesEucKrUcsProfile CharsetCodecBase::s_eucKrProfile;
const SceCesEucKrUcsProfile *CharsetCodecBase::s_eucKrProfilePtr = NULL;
SceCesMbcsUcsContext CharsetCodecBase::s_eucCnContext;
SceCesEucCnUcsProfile CharsetCodecBase::s_eucCnProfile;
const SceCesEucCnUcsProfile *CharsetCodecBase::s_eucCnProfilePtr = NULL;
SceCesMbcsUcsContext CharsetCodecBase::s_big5Context;
SceCesBig5UcsProfile CharsetCodecBase::s_big5Profile;
const SceCesBig5UcsProfile *CharsetCodecBase::s_big5ProfilePtr = NULL;
SceCesUcsContext CharsetCodecBase::s_ucsContext;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_asciiProfile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_iso8859_1Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_iso8859_2Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_iso8859_3Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_iso8859_4Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_iso8859_5Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_iso8859_6Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_iso8859_7Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_iso8859_8Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_iso8859_9Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_iso8859_10Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_iso8859_13Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_iso8859_14Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_iso8859_15Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_iso8859_16Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_cp1250Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_cp1251Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_cp1252Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_cp1253Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_cp1254Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_cp1255Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_cp1256Profile = NULL;
const SceCesSbcsUcsProfile *CharsetCodecBase::s_koi8RProfile = NULL;
const SceCesGbUcsProfile *CharsetCodecBase::s_gb18030ProfilePtr = NULL;
SceCesGbUcsProfile CharsetCodecBase::s_gb18030Profile;

CharsetCodecBase::CharsetCodecBase()
	: m_mode(0)
{
	if (!s_cesInitialized) {
		bool ok = true;
		s_sjisProfilePtr = sceCesUcsProfileInitSJis1997Cp932(&s_sjisProfile);
		if (sceCesMbcsUcsContextInit(&s_sjisContext, (const SceCesMbcsUcsProfile *)s_sjisProfilePtr) != 0 ||
		    sceCesSetErrorOperation((CesStrContext *)&s_sjisContext, SCE_CES_ERROR_UNASSIGNED_CODE, 3) != 0 ||
		    sceCesSetReplacementCharUCode((SceCesUcsContext *)&s_sjisContext, '_') != 0)
			ok = false;

		s_eucJpProfilePtr = sceCesUcsProfileInitEucJpCp51932(&s_eucJpProfile);
		if (sceCesMbcsUcsContextInit(&s_eucJpContext, (const SceCesMbcsUcsProfile *)s_eucJpProfilePtr) != 0)
			ok = false;

		s_eucKrProfilePtr = sceCesUcsProfileInitEucKr(&s_eucKrProfile);
		if (sceCesMbcsUcsContextInit(&s_eucKrContext, (const SceCesMbcsUcsProfile *)s_eucKrProfilePtr) != 0)
			ok = false;

		s_eucCnProfilePtr = sceCesUcsProfileInitEucCnGb2312(&s_eucCnProfile);
		if (sceCesMbcsUcsContextInit(&s_eucCnContext, (const SceCesMbcsUcsProfile *)s_eucCnProfilePtr) != 0)
			ok = false;

		s_big5ProfilePtr = sceCesUcsProfileInitBig5Cp950(&s_big5Profile);
		if (sceCesMbcsUcsContextInit(&s_big5Context, (const SceCesMbcsUcsProfile *)s_big5ProfilePtr) != 0)
			ok = false;

		sceCesUcsContextInit(&s_ucsContext);
		if (sceCesSetErrorOperation((CesStrContext *)&s_ucsContext, SCE_CES_ERROR_UNASSIGNED_CODE, 3) != 0 ||
		    sceCesSetReplacementCharUCode(&s_ucsContext, '_') != 0)
			ok = false;

		s_asciiProfile = sceCesRefersUcsProfileAscii();
		s_iso8859_1Profile = sceCesRefersUcsProfileIso8859_1();
		s_iso8859_2Profile = sceCesRefersUcsProfileIso8859_2();
		s_iso8859_3Profile = sceCesRefersUcsProfileIso8859_3();
		s_iso8859_4Profile = sceCesRefersUcsProfileIso8859_4();
		s_iso8859_5Profile = sceCesRefersUcsProfileIso8859_5();
		s_iso8859_6Profile = sceCesRefersUcsProfileIso8859_6();
		s_iso8859_7Profile = sceCesRefersUcsProfileIso8859_7();
		s_iso8859_8Profile = sceCesRefersUcsProfileIso8859_8();
		s_iso8859_9Profile = sceCesRefersUcsProfileIso8859_9();
		s_iso8859_10Profile = sceCesRefersUcsProfileIso8859_10();
		s_iso8859_13Profile = sceCesRefersUcsProfileIso8859_13();
		s_iso8859_14Profile = sceCesRefersUcsProfileIso8859_14();
		s_iso8859_15Profile = sceCesRefersUcsProfileIso8859_15();
		s_iso8859_16Profile = sceCesRefersUcsProfileIso8859_16();
		s_cp1250Profile = sceCesRefersUcsProfileCp1250();
		s_cp1251Profile = sceCesRefersUcsProfileCp1251();
		s_cp1252Profile = sceCesRefersUcsProfileCp1252();
		s_cp1253Profile = sceCesRefersUcsProfileCp1253();
		s_cp1254Profile = sceCesRefersUcsProfileCp1254();
		s_cp1255Profile = sceCesRefersUcsProfileCp1255();
		s_cp1256Profile = sceCesRefersUcsProfileCp1256();
		s_koi8RProfile = sceCesRefersUcsProfileKoi8R();
		s_gb18030ProfilePtr = sceCesUcsProfileInitGb18030_2000(&s_gb18030Profile);

		if (ok)
			s_cesInitialized = true;
	}

	m_outBuf = new ByteArrayOutputStream();
}

CharsetCodecBase::~CharsetCodecBase()
{
	if (m_outBuf) {
		delete m_outBuf;
		m_outBuf = NULL;
	}
}

int CharsetCodecBase::InitIso2022Context()
{
	SceCesIso2022JpUcsProfile *prof = sceCesUcsProfileInitIso2022JpCp50221(&m_iso2022Profile);
	int ret = sceCesIso2022UcsContextInit(&m_iso2022Context, prof);
	if (ret != 0)
		return ret;
	m_activeIso2022Context = &m_iso2022Context;
	ret = sceCesSetErrorOperation((CesStrContext *)&m_iso2022Context, SCE_CES_ERROR_UNASSIGNED_CODE, 3);
	if (ret != 0)
		return ret;
	ret = sceCesUcsSetReplacementCharCode((SceCesUcsContext *)&m_iso2022Context, '_');
	if (ret != 0)
		return ret;
	return 0;
}

CharsetCodecInputStream::CharsetCodecInputStream(IbisInputStream *stream, CharsetCodecBase *codec)
	: m_stream(stream)
	, m_codec(codec)
{
}

void CharsetCodecInputStream::Close()
{
	m_codec = NULL;
}

CharsetCodecInputStream::~CharsetCodecInputStream()
{
	Close();
}

int CharsetCodecInputStream::Read(char *buffer, int offset, int length)
{
	if (!buffer || !m_stream || !m_codec)
		return 0;

	unsigned int pos = (unsigned int)offset;
	while (true) {
		if ((unsigned int)m_codec->GetMaxCharBytes() + pos > (unsigned int)length)
			return (int)pos;
		int n = m_codec->DecodeChunk(m_stream, buffer + pos, (int)((unsigned int)length - pos));
		if (n < 0)
			return n;
		pos += (unsigned int)n;
		if (n == 0 || pos >= (unsigned int)length)
			break;
	}
	return (int)(pos - (unsigned int)offset);
}

int CharsetCodecInputStream::Skip(int count)
{
	if (!m_stream || !m_codec)
		return 0;
	return m_codec->Skip(m_stream, count);
}
