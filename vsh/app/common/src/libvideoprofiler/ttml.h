/*
 * SceVideoProfiler's timed-text reader: TTML (SMPTE-TT) subtitle documents, one per sample of
 * a video's ".m4t" timed-text MP4, parsed with sce::Xml's SAX parser into cues the video
 * player draws. Every function is exported; no Sony name survives, so the names are ours.
 */
#ifndef LIBVIDEOPROFILER_TTML_H
#define LIBVIDEOPROFILER_TTML_H

#include <scetypes.h>
#include <xml/xml.h>
#include <xml/xml_sax_document_handler.h>

#include "videoprofiler_memory.h"

/* the timed-text reader's errors */
#define VIDEO_PROFILER_ERROR_INVALID_ARGUMENT	0x80103C01
#define VIDEO_PROFILER_ERROR_NOT_READY		0x80103C02
#define VIDEO_PROFILER_ERROR_TOO_LARGE		0x80103C03
#define VIDEO_PROFILER_ERROR_END_OF_DATA	0x80103C04
#define VIDEO_PROFILER_ERROR_INTERNAL		0x80103C08
#define VIDEO_PROFILER_ERROR_XML		0x80103C13

/* a keyword and the value it stands for; tables end with { 0, NULL } */
struct TtmlKeyword {
	int id;
	const char *name;
};

/* the TTML element names (TtmlElement::GetElementId) */
enum TtmlElementId {
	TTML_ELEMENT_P = 1,
	TTML_ELEMENT_TT = 2,
	TTML_ELEMENT_BODY = 3,
	TTML_ELEMENT_SPAN = 4,
	TTML_ELEMENT_REGION = 5,
	TTML_ELEMENT_STYLE = 6,
	TTML_ELEMENT_BR = 7
};

/* the TTML attribute names (TtmlElement::GetAttributeId) */
enum TtmlAttributeId {
	TTML_ATTR_STYLE = 1,
	TTML_ATTR_REGION = 2,
	TTML_ATTR_BEGIN = 3,
	TTML_ATTR_DUR = 4,
	TTML_ATTR_END = 5,
	TTML_ATTR_ID = 6,
	TTML_ATTR_FRAME_RATE = 7,
	TTML_ATTR_LANG = 8,
	TTML_ATTR_COLOR = 9,
	TTML_ATTR_BACKGROUND_COLOR = 10,
	TTML_ATTR_EXTENT = 11,
	TTML_ATTR_ORIGIN = 12,
	TTML_ATTR_TEXT_ALIGN = 13,
	TTML_ATTR_DISPLAY_ALIGN = 14,
	TTML_ATTR_FONT_FAMILY = 15,
	TTML_ATTR_FONT_STYLE = 16,
	TTML_ATTR_FONT_SIZE = 17,
	TTML_ATTR_TEXT_DECORATION = 18,
	TTML_ATTR_SPACE = 19
};

/* time expression units */
enum TtmlTimeUnit {
	TTML_TIME_HOURS = 1,
	TTML_TIME_MINUTES = 2,
	TTML_TIME_SECONDS = 3,
	TTML_TIME_MILLISECONDS = 4,
	TTML_TIME_FRAMES = 5,
	TTML_TIME_TICKS = 6
};

/* length units */
enum TtmlLengthUnit {
	TTML_LENGTH_PERCENT = 1,
	TTML_LENGTH_PIXELS = 2,
	TTML_LENGTH_EM = 3,
	TTML_LENGTH_CELLS = 4
};

/* xml:lang values; anything else is TTML_LANG_OTHER */
enum TtmlLanguage {
	TTML_LANG_EN = 2,
	TTML_LANG_FR = 3,
	TTML_LANG_ES = 4,
	TTML_LANG_DE = 5,
	TTML_LANG_IT = 6,
	TTML_LANG_OTHER = 19
};

/* tts:textAlign / tts:displayAlign */
enum TtmlAlign {
	TTML_ALIGN_BEFORE = 1,
	TTML_ALIGN_AFTER = 2,
	TTML_ALIGN_LEFT = 3,
	TTML_ALIGN_CENTER = 4,
	TTML_ALIGN_RIGHT = 5,
	TTML_ALIGN_START = 6,
	TTML_ALIGN_END = 7
};

/* tts:fontStyle and tts:textDecoration, or-ed into one word */
#define TTML_FONT_ITALIC	0x01
#define TTML_FONT_OBLIQUE	0x02
#define TTML_FONT_UNDERLINE	0x10
#define TTML_FONT_LINE_THROUGH	0x20
#define TTML_FONT_OVERLINE	0x40

/* a list of heap objects the list does not own; nodes come from the module's heap */
template <typename T> class TtmlList {
public:
	struct Node {
		int index;
		T *data;
		Node *next;
	};

	~TtmlList()
	{
		Clear();
	}

	void Clear()
	{
		if (count != 0) {
			Node *node = head;
			head = NULL;
			for (int i = 0; i < count; i++) {
				if (node != NULL) {
					Node *next = node->next;
					delete node;
					node = next;
				}
			}
		}
		count = 0;
	}

	/* deletes the objects as well */
	void DeleteAll()
	{
		int n = count;
		for (int i = 0; i < n; i++) {
			T **data = At(i);
			if (*data != NULL) {
				delete *data;
				*data = NULL;
			}
		}
		Clear();
	}

	T **At(int index)
	{
		Node *node = head;
		for (int i = 0; i < count; i++) {
			if (i == index)
				return &node->data;
			node = node->next;
		}
		return NULL;
	}

	int Append(T *data)
	{
		int index = count;
		Node *node = new (VideoProfilerGetHeap()) Node;
		node->index = index;
		node->data = data;
		node->next = NULL;
		Node *last = head;
		for (int i = 0; i < count && last != NULL; i++) {
			if (last->next == NULL) {
				last->next = node;
				return ++count;
			}
			last = last->next;
		}
		head = node;
		return ++count;
	}

	Node *head;
	int count;
};

/* a <region>: where cues go */
struct TtmlRegion {
	int reserved;
	char id[64];
	SceUInt32 width;		/* tts:extent, in pixels of the 960x544 screen */
	SceUInt32 height;
	SceUInt32 x;			/* tts:origin */
	SceUInt32 y;
	bool hasColor;
	SceUInt32 color;		/* 0xRRGGBBAA */
	bool hasBackgroundColor;
	SceUInt32 backgroundColor;
	int writingMode;		/* never parsed: stays 0 */
	int displayAlign;
	int textAlign;
	int reservedMid;
	int style;			/* index of the style= the region names */
};

/* a <style> */
struct TtmlStyle {
	char id[64];
	bool hasColor;
	SceUInt32 color;
	bool hasBackgroundColor;
	SceUInt32 backgroundColor;
	int fontFamily;
	SceUInt32 fontFlags;		/* TTML_FONT_* */
	SceUInt32 fontSize;
	int reserved;
};

/* one cue: a <p> and the up to two <span>s inside it, as the reader hands it out */
struct TtmlCue {
	int reserved[2];
	SceUInt64 defaultEnd;		/* the end of a <p> with neither end nor dur */
	SceUInt32 timescale;		/* of begin/dur/end: 90 kHz */
	int language;			/* TtmlLanguage */
	float frameRate;
	int slot;			/* the region's index; the reader numbers cues 0..3 here */
	int regionCount;
	float width;
	float height;
	float x;
	float y;
	SceUInt32 regionColor;
	SceUInt32 regionBackgroundColor;
	int writingMode;
	int displayAlign;
	int textAlign;
	int fontFamily;
	float fontSize;
	SceUInt32 runCount;			/* runs of text: the <p>'s own and a <span>'s */
	SceUInt32 fontFlags[2];
	SceUInt32 backgroundColor[2];
	SceUInt32 color[2];
	SceUInt32 textOffset[2];	/* each run's place in text; [0] of the <p> is unused */
	SceUInt32 textLength[2];	/* [0]: the whole text's length */
	SceUInt64 begin;
	SceUInt64 duration;
	SceUInt64 end;
	char text[512];
};

/* the state of the document being parsed */
struct TtmlDocument {
	TtmlList<TtmlRegion> regions;
	TtmlList<TtmlStyle> styles;
	TtmlCue cue;
	SceUInt64 paragraphBegin;	/* the <p>'s times, which a <span> starts from */
	SceUInt64 paragraphDuration;
	SceUInt64 paragraphEnd;
	bool preserveSpace;		/* xml:space="preserve" on <body> */
	bool cuePending;		/* a <p> was read and its cue is not handed out */
	char reserved[7];
	bool inParagraph;
	bool keepWhiteSpace;		/* what the parser was last told */
	bool inSpan;
	SceUInt64 duration;		/* of the timed-text track, in 90 kHz */
	int reservedMid;
	int spanIndex;
	int reservedTail[2];
};

/* an element; Parse() reads its attributes into the document */
class TtmlElement {
public:
	TtmlElement(void *owner);
	virtual ~TtmlElement();
	virtual void Parse(void *userData, const sce::Xml::AttributeList *attrList,
			   TtmlDocument *document);
	virtual void Begin() {}
	virtual void OnAttribute(int id, const sce::Xml::Attr *attr) {}
	virtual void End() {}

	static int GetAttributeId(const sce::Xml::String &name);
	int ParseTime(char *str, SceUInt32 rate, SceUInt64 *time);
	int ParseOptionalTime(char *str, SceUInt32 rate, SceUInt64 *time);
	int GetLanguage(const char *str);
	SceUInt32 ParseColor(const char *str);
	int ParseLength(char *str, int index, int screen, float *length);
	int FindStyle(const char *id);
	int FindRegion(const char *id);
	int GetAlign(const char *str);
	int GetFontFamily(const char *str);
	int GetFontStyle(const char *str);
	int GetTextDecoration(const char *str);
	static TtmlElement *Create(int id, void *owner);
	static int GetElementId(const sce::Xml::String *name);

protected:
	const sce::Xml::AttributeList *attrList;
	TtmlDocument *document;
	char value[128];		/* the attribute being read */
	void *owner;
	TtmlElement *child;
};

class TtmlParagraph : public TtmlElement {
public:
	TtmlParagraph() : TtmlElement(NULL), reserved(0), reservedMid(0), hasColor(false),
		hasBackgroundColor(false) {}
	virtual void Begin();
	virtual void OnAttribute(int id, const sce::Xml::Attr *attr);
	virtual void End();

private:
	int reserved;
	int reservedMid;
	bool hasColor;
	bool hasBackgroundColor;
};

class TtmlRoot : public TtmlElement {
public:
	TtmlRoot() : TtmlElement(NULL) {}
	virtual void Begin();
	virtual void OnAttribute(int id, const sce::Xml::Attr *attr);
};

class TtmlBody : public TtmlElement {
public:
	TtmlBody() : TtmlElement(NULL) {}
	virtual void Begin();
	virtual void OnAttribute(int id, const sce::Xml::Attr *attr);
};

class TtmlRegionElement : public TtmlElement {
public:
	TtmlRegionElement() : TtmlElement(NULL), region(NULL), duplicate(false) {}
	virtual void Begin();
	virtual void OnAttribute(int id, const sce::Xml::Attr *attr);
	virtual void End();

private:
	TtmlRegion *region;
	bool duplicate;
};

class TtmlStyleElement : public TtmlElement {
public:
	TtmlStyleElement() : TtmlElement(NULL), style(NULL), duplicate(false) {}
	virtual void Begin();
	virtual void OnAttribute(int id, const sce::Xml::Attr *attr);
	virtual void End();

private:
	TtmlStyle *style;
	bool duplicate;
};

class TtmlSpan : public TtmlElement {
public:
	TtmlSpan() : TtmlElement(NULL), active(false), begin(0), end(0) {}
	virtual void Begin();
	virtual void OnAttribute(int id, const sce::Xml::Attr *attr);
	virtual void End();

private:
	bool active;
	SceUInt64 begin;
	SceUInt64 end;
};

class TtmlReader;

/* the SAX callbacks; userData is the TtmlReader */
class TtmlHandler : public sce::Xml::Sax::DocumentHandler {
public:
	virtual int startDocument(void *userData);
	virtual int startElement(void *userData, const sce::Xml::String *name,
				 const sce::Xml::AttributeList *attrList);
	virtual int characters(void *userData, const sce::Xml::String *ch);
	virtual int endElement(void *userData, const sce::Xml::String *name);
	virtual int endDocument(void *userData);
	virtual int skippedText(void *userData, sce::Xml::TokenType tokenType,
				const sce::Xml::String *text);
	virtual int entityData(void *userData, sce::Xml::EntityType entityType,
			       const sce::Xml::String *name);
	virtual void fatalError(void *userData, int errCode);

	int reserved;
	TtmlDocument document;
};

class VideoProfilerFile;

/* the allocator the reader gives sce::Xml (built by the reader's owner, not here) */
class TtmlAllocator : public sce::Xml::MemAllocator {
public:
	virtual void *allocate(size_t size, void *userData);
	virtual void deallocate(void *ptr, void *userData);
};

/* reads the cues of a video's timed-text track */
class TtmlReader {
public:
	void SetCue(const TtmlCue *cue);
	int OpenTrack();
	int Initialize();
	int CloseTrack();
	int Terminate();
	int Seek(SceUInt64 time);
	int Parse(const char *text, SceSize size, bool isFinal);
	int ReadSample();
	int ReadChunk(const char **chunk, SceSize *size);
	int GetCue(TtmlCue *cue);
	int Reset();

	int reserved[2];
	sce::Xml::Sax::Parser *parser;
	TtmlHandler handler;
	TtmlAllocator allocator;
	sce::Xml::InitParameter initParam;
	sce::Xml::Initializer initializer;
	TtmlCue cue;
	bool cueReady;
	SceUInt64 time;			/* of the next sample */
	SceUInt64 lastTime;
	SceUInt64 duration;
	char *buffer;			/* the current sample */
	SceSize sampleSize;
	SceSize offset;			/* how much of it the parser has */
	VideoProfilerFile *file;
	int reservedMid;
	int cueCount;
	int error;
	void *library;			/* the SceLibFflVuMp4 objects */
	void *reader;
	void *movie;
	void *track;
	SceUInt32 timescale;
};

#endif /* LIBVIDEOPROFILER_TTML_H */
