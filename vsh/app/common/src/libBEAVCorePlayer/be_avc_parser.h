/*
 * AVC access unit parsers: the parameter sets they keep, the parser that finds access unit
 * boundaries in an elementary stream ("ignbound") and the parser for streams whose container
 * gives the boundaries ("usebound").
 *
 * The class, member and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_AVC_PARSER_H
#define BE_AVC_PARSER_H

#include <stdint.h>
#include <scetypes.h>
#include "be_frame_parser.h"
#include "be_hash_map.h"

#define BE_AVC_PARAMETER_SETS_KIND	50000000

/* The highest id a sequence or picture parameter set can have. */
#define BE_AVC_MAX_PARAMETER_SET_ID	255

/* A sequence parameter set and what the parsers read from it. */
struct BeAvcSps {
	uint8_t *data;		/* the NAL unit */
	const uint8_t *payload;	/* its RBSP, after the NAL header */
	SceSize size;
	uint8_t profileIdc;
	uint8_t levelIdc;
	uint8_t log2MaxFrameNum;
	uint8_t picOrderCntType;
	uint8_t log2MaxPicOrderCntLsb;
	uint8_t maxNumRefFrames;
	bool frameMbsOnly;
	bool deltaPicOrderAlwaysZero;
	uint16_t width;
	uint16_t height;
};

/* A picture parameter set and what the parsers read from it. */
struct BeAvcPps {
	uint8_t *data;		/* the NAL unit */
	const uint8_t *payload;	/* its RBSP, after the NAL header */
	SceSize size;
	int spsId;
	bool bottomFieldPicOrderInFramePresent;
};

/* The parameter sets a stream has sent, by id. */
class BeAvcParameterSets : public BeNamedObject {
public:
	BeAvcParameterSets();
	virtual ~BeAvcParameterSets();

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_AVC_PARAMETER_SETS_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (!this || !iface)
			return false;
		iface->object = this;
		iface->kind = BE_AVC_PARAMETER_SETS_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	/* Sets up the maps, or empties them when they are. */
	void Init();
	/* Drops every parameter set. */
	void Clear();
	void Term();

	/*
	 * Keeps the parameter set in the NAL unit of size bytes at nal, whose RBSP starts at payload;
	 * *changed tells whether it is new. Returns its id, or -1.
	 */
	int PutSps(const uint8_t *nal, SceSize size, const uint8_t *payload, bool *changed);
	int PutPps(const uint8_t *nal, SceSize size, const uint8_t *payload, bool *changed);

	/* The parameter set with the id, or 0. */
	BeAvcSps *GetSps(int id)
	{
		return m_spsMap.Get(id);
	}

	BeAvcPps *GetPps(int id)
	{
		return m_ppsMap.Get(id);
	}

	bool m_ready;
	BeHashMap<int, BeAvcSps *> m_spsMap;
	BeHashMap<int, BeAvcPps *> m_ppsMap;
};

/* What BeAvcFrameParser carries from one Parse call to the next. */
struct BeAvcFrameState {
	bool unspecifiedNal;		/* the access unit holds a NAL unit of an unspecified type */
	bool keyFrame;			/* the access unit holds an IDR picture */
	uint8_t primaryPicType;		/* of the access unit delimiter, or 8 without one */
	int start;			/* of the access unit found so far, or -1 */
	int next;			/* where the search goes on, or -1 */
	const uint8_t *configPos;	/* where the parameter sets the access unit lacks belong */
	int reserved;
	const uint8_t *data;		/* the buffer start and next are offsets in */
	uint8_t pictureType;
	const uint8_t *caption;		/* the closed caption data of the access unit */
	uint16_t captionSize;
	int sliceStart;
	int spsId;
	int ppsId;
	bool hasSps;			/* the access unit carries its sequence parameter set */
	bool hasPps;			/* and its picture parameter set */
};

class BeAvcFrameParser : public BeMediaParser {
public:
	BeAvcFrameParser();
	virtual ~BeAvcFrameParser();
	virtual void Reset(const BeFrameParserOption *option);
	virtual int Parse(BeMediaFrame *frame, bool final);

	/* Finds the next access unit and keeps the parameter sets it carries. */
	int FindAccessUnit(const uint8_t *data, SceSize size, const uint8_t **start, int *length,
			   bool *keyFrame);

private:
	bool m_ready;
	BeAvcFrameState m_state;
	BeAvcParameterSets m_parameterSets;
	uint16_t m_width;
	uint16_t m_height;
};

class BeAvcUnitParser : public BeMediaParser {
public:
	BeAvcUnitParser();
	virtual ~BeAvcUnitParser();
	virtual void Reset(const BeFrameParserOption *option);
	virtual int Parse(BeMediaFrame *frame, bool final);

private:
	bool m_ready;
	BeAvcParameterSets m_parameterSets;
	uint16_t m_width;
	uint16_t m_height;
};

#endif
