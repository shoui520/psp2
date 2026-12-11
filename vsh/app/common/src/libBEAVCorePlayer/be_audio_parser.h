/* Audio access unit parsers. The class and field names are inferred. */
#ifndef BE_AUDIO_PARSER_H
#define BE_AUDIO_PARSER_H

#include "be_au_desc.h"

#define BE_AUDIO_PARSER_KIND 120000
#define BE_AUDIO_FRAME_INTRA 'I'

struct BeAudioFrame {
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
	virtual void Reset() = 0;
	virtual int Parse(BeAudioFrame *frame, bool final) = 0;
};

class BeAudioParser : public BeFrameParser {
public:
	virtual ~BeAudioParser() {}
	static int GetVersion() { return 1; }
	static bool IsKindOf(int kind) { return kind == BE_AUDIO_PARSER_KIND; }
	virtual bool GetInterface(BeInterface *iface)
	{
		if (!this || !iface)
			return false;
		iface->object = this;
		iface->kind = BE_AUDIO_PARSER_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}
};

class BeAc3FrameParser : public BeAudioParser {
public:
	BeAc3FrameParser();
	virtual ~BeAc3FrameParser();
	virtual void Reset();
	virtual int Parse(BeAudioFrame *frame, bool final);
};

class BeAc3UnitParser : public BeAudioParser {
public:
	BeAc3UnitParser();
	virtual ~BeAc3UnitParser();
	virtual void Reset();
	virtual int Parse(BeAudioFrame *frame, bool final);
};
class BeEac3FrameParser : public BeFrameParser {
public:
	BeEac3FrameParser();
	virtual ~BeEac3FrameParser();
	virtual void Reset();
	virtual int Parse(BeAudioFrame *frame, bool final);
};

class BeEac3UnitParser : public BeFrameParser {
public:
	BeEac3UnitParser();
	virtual ~BeEac3UnitParser();
	virtual void Reset();
	virtual int Parse(BeAudioFrame *frame, bool final);
};
#endif
