#pragma once

#include "ByteArrayOutputStream.h"
#include "InputStream.h"
#include "Object.h"

extern "C" {
#include <ces/error.h>
#include <MBCS/ces_mbcs_context.h>
#include <UCS/ces_ucs_context.h>
#include <SBCS/ces_sbcs_profile.h>
#include <JIS/ces_jis_profile.h>
#include <GB/ces_gb_profile.h>
#include <KS/ces_ks_profile.h>
#include <Big5/ces_big5_profile.h>
int sceCesIso2022UcsContextInit(SceCesMbcsUcsContext *context, const SceCesJisUcsProfile *prof);
int sceCesSetErrorOperation(CesStrContext *context, int errCode, uint32_t op);
}

class CharsetCodecBase : public IbisObject {
public:
	CharsetCodecBase();
	virtual ~CharsetCodecBase();

	virtual void SetSourceCharset(int charsetId) = 0;
	virtual int GetMaxCharBytes() = 0;
	virtual int DecodeChunk(IbisInputStream *stream, char *outBuf, int outMax) = 0;
	virtual int Skip(IbisInputStream *stream, int count)
	{
		(void)stream;
		(void)count;
		return 0;
	}

	int InitIso2022Context();

protected:
	static bool s_cesInitialized;
	static SceCesMbcsUcsContext s_sjisContext;
	static SceCesJisUcsProfile s_sjisProfile;
	static const SceCesJisUcsProfile *s_sjisProfilePtr;
	static SceCesMbcsUcsContext s_eucJpContext;
	static SceCesJisUcsProfile s_eucJpProfile;
	static const SceCesJisUcsProfile *s_eucJpProfilePtr;
	static SceCesMbcsUcsContext s_eucKrContext;
	static SceCesEucKrUcsProfile s_eucKrProfile;
	static const SceCesEucKrUcsProfile *s_eucKrProfilePtr;
	static SceCesMbcsUcsContext s_eucCnContext;
	static SceCesEucCnUcsProfile s_eucCnProfile;
	static const SceCesEucCnUcsProfile *s_eucCnProfilePtr;
	static SceCesMbcsUcsContext s_big5Context;
	static SceCesBig5UcsProfile s_big5Profile;
	static const SceCesBig5UcsProfile *s_big5ProfilePtr;
	static SceCesUcsContext s_ucsContext;
	static const SceCesSbcsUcsProfile *s_asciiProfile;
	static const SceCesSbcsUcsProfile *s_iso8859_1Profile;
	static const SceCesSbcsUcsProfile *s_iso8859_2Profile;
	static const SceCesSbcsUcsProfile *s_iso8859_3Profile;
	static const SceCesSbcsUcsProfile *s_iso8859_4Profile;
	static const SceCesSbcsUcsProfile *s_iso8859_5Profile;
	static const SceCesSbcsUcsProfile *s_iso8859_6Profile;
	static const SceCesSbcsUcsProfile *s_iso8859_7Profile;
	static const SceCesSbcsUcsProfile *s_iso8859_8Profile;
	static const SceCesSbcsUcsProfile *s_iso8859_9Profile;
	static const SceCesSbcsUcsProfile *s_iso8859_10Profile;
	static const SceCesSbcsUcsProfile *s_iso8859_13Profile;
	static const SceCesSbcsUcsProfile *s_iso8859_14Profile;
	static const SceCesSbcsUcsProfile *s_iso8859_15Profile;
	static const SceCesSbcsUcsProfile *s_iso8859_16Profile;
	static const SceCesSbcsUcsProfile *s_cp1250Profile;
	static const SceCesSbcsUcsProfile *s_cp1251Profile;
	static const SceCesSbcsUcsProfile *s_cp1252Profile;
	static const SceCesSbcsUcsProfile *s_cp1253Profile;
	static const SceCesSbcsUcsProfile *s_cp1254Profile;
	static const SceCesSbcsUcsProfile *s_cp1255Profile;
	static const SceCesSbcsUcsProfile *s_cp1256Profile;
	static const SceCesSbcsUcsProfile *s_koi8RProfile;
	static const SceCesGbUcsProfile *s_gb18030ProfilePtr;
	static SceCesGbUcsProfile s_gb18030Profile;

	int m_sourceCharset;
	int m_mode;
	ByteArrayOutputStream *m_outBuf;
	SceCesJisUcsProfile m_iso2022Profile;
	unsigned char m_iso2022ProfilePad[0x80 - sizeof(SceCesJisUcsProfile)];
	SceCesMbcsUcsContext m_iso2022Context;
	SceCesMbcsUcsContext *m_activeIso2022Context;
};

class CharsetCodecInputStream : public IbisInputStream {
public:
	CharsetCodecInputStream(IbisInputStream *stream, CharsetCodecBase *codec);
	virtual ~CharsetCodecInputStream();

	virtual int Read(char *buffer, int offset, int length);
	virtual int Read() { return -1; }
	virtual void Close();
	virtual int Skip(int count);

private:
	IbisInputStream *m_stream;
	CharsetCodecBase *m_codec;
};
