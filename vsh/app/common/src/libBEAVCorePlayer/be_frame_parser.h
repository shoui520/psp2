/* Access unit parsers. The class and field names are inferred. */
#ifndef BE_FRAME_PARSER_H
#define BE_FRAME_PARSER_H

#include "be_au_desc.h"

#define BE_FRAME_PARSER_KIND 120000
#define BE_FRAME_INTRA 'I'

struct BeFrameParserOption {
	int kind;
	char mode;
	int flags;
};

struct BeMediaFrame {
	const uint8_t *data;
	SceUInt32 size;
	char type;
	BeComponentLink *format;
};

class BeFrameParser : public BeNamedObject {
public:
	BeFrameParser()
	{
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}
	virtual ~BeFrameParser() {}
	virtual void Reset(const BeFrameParserOption *option) = 0;
	virtual int Parse(BeMediaFrame *frame, bool final) = 0;
};

class BeMediaParser : public BeFrameParser {
public:
	virtual ~BeMediaParser() {}
	static int GetVersion() { return 1; }
	static bool IsKindOf(int kind) { return kind == BE_FRAME_PARSER_KIND; }
	virtual bool GetInterface(BeInterface *iface)
	{
		if (!this || !iface)
			return false;
		iface->object = this;
		iface->kind = BE_FRAME_PARSER_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}
};

class BeAc3FrameParser : public BeMediaParser {
public:
	BeAc3FrameParser();
	virtual ~BeAc3FrameParser();
	virtual void Reset(const BeFrameParserOption *option);
	virtual int Parse(BeMediaFrame *frame, bool final);
};

class BeAc3UnitParser : public BeMediaParser {
public:
	BeAc3UnitParser();
	virtual ~BeAc3UnitParser();
	virtual void Reset(const BeFrameParserOption *option);
	virtual int Parse(BeMediaFrame *frame, bool final);
};
class BeAacFrameParser : public BeMediaParser {
public:
	BeAacFrameParser();
	virtual ~BeAacFrameParser();
	virtual void Reset(const BeFrameParserOption *option);
	virtual int Parse(BeMediaFrame *frame, bool final);
};

class BeAacUnitParser : public BeMediaParser {
public:
	BeAacUnitParser();
	virtual ~BeAacUnitParser();
	virtual void Reset(const BeFrameParserOption *option);
	virtual int Parse(BeMediaFrame *frame, bool final);
};

class BeEac3FrameParser : public BeFrameParser {
public:
	BeEac3FrameParser();
	virtual ~BeEac3FrameParser();
	virtual void Reset(const BeFrameParserOption *option);
	virtual int Parse(BeMediaFrame *frame, bool final);
};

class BeEac3UnitParser : public BeFrameParser {
public:
	BeEac3UnitParser();
	virtual ~BeEac3UnitParser();
	virtual void Reset(const BeFrameParserOption *option);
	virtual int Parse(BeMediaFrame *frame, bool final);
};

class BeMp3FrameParser : public BeMediaParser {
public:
	BeMp3FrameParser();
	virtual ~BeMp3FrameParser();
	virtual void Reset(const BeFrameParserOption *option);
	virtual int Parse(BeMediaFrame *frame, bool final);
};

class BeMpegVideoFrameParser : public BeMediaParser {
public:
	BeMpegVideoFrameParser();
	virtual ~BeMpegVideoFrameParser();
	virtual void Reset(const BeFrameParserOption *option);
	virtual int Parse(BeMediaFrame *frame, bool final);

private:
	int FindPicture(const uint8_t *data, int length, const uint8_t **start, int *size, uint8_t *type);
	bool m_ready;
	int m_start;
	int m_next;
	uint16_t m_temporalReference;
	uint8_t m_type;
	unsigned int m_expected;
	struct Caption {
		const uint8_t *data;
		uint16_t size;
	} m_caption;
	char m_mode;
	int m_pictures;
	int m_userDataState;
};

class BeMpegVideoUnitParser : public BeMediaParser {
public:
	BeMpegVideoUnitParser();
	virtual ~BeMpegVideoUnitParser();
	virtual void Reset(const BeFrameParserOption *option);
	virtual int Parse(BeMediaFrame *frame, bool final);

private:
	bool m_ready;
	char m_mode;
	int m_pictures;
	unsigned int m_expected;
};

#endif
