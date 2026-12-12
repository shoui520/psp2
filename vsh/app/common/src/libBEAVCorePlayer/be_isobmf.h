/*
 * SceBeisobmf, the ISO base media file parser behind the player's MP4 source: the box and field
 * accessors the player reads parsed boxes through, and the box kinds the parser reports.
 *
 * The imports carry the exporter's NID names; the comments give the names the NID database
 * knows them by.
 */
#ifndef BE_ISOBMF_H
#define BE_ISOBMF_H

#include <stdint.h>
#include <scetypes.h>
#include "be_mem.h"

/* A parsed box and a parser, opaque to the player. */
class IsoBox;
class IsoParser;
class IsoTree;

extern "C" {
/* the parser's allocator, set with the player's */
void SceBeisobmf_958E4F24(BeAllocFunc allocFunc, BeMemalignFunc memalignFunc, BeFreeFunc freeFunc);
/* isobmf_box_getmember_ptr: the data of the box's field, 0 when the box has no such field */
void *SceBeisobmf_B0208E0C(IsoBox *box, const char *fieldName);
/* isobmf_box_getmember_type */
uint32_t SceBeisobmf_9722FE78(IsoBox *box, const char *fieldName);
/* isobmf_box_getmember_length */
uint32_t SceBeisobmf_1047C50A(IsoBox *box, const char *fieldName);
/* isobmf_box_getchildbox */
IsoBox *SceBeisobmf_35EFA733(IsoBox *box);
/* isobmf_box_getnextbox */
IsoBox *SceBeisobmf_D086C0EC(IsoBox *box);
/* isobmf_box_getflags32b */
uint32_t SceBeisobmf_F9EA95DA(IsoBox *box);
/* isobmf_box_gettype: the box's kind (BE_ISOBMF_BOX_*) */
uint32_t SceBeisobmf_18B99048(IsoBox *box);
/* the box's offset in the file */
uint64_t SceBeisobmf_D643E393(IsoBox *box);
/* how far the box is read (BE_ISOBMF_BOX_PARTIAL, BE_ISOBMF_BOX_COMPLETE) */
int SceBeisobmf_72F99D98(IsoBox *box);
/* a new parser */
IsoParser *SceBeisobmf_82FDC702(void);
/* deletes the parser */
void SceBeisobmf_A70C1132(IsoParser *parser);
/* the tree of the boxes parsed */
IsoTree *SceBeisobmf_B66791B3(IsoParser *parser);
/* starts the parser over */
int SceBeisobmf_D310B27E(IsoParser *parser);
/* the file offset the parser wants its next data from */
uint64_t SceBeisobmf_71AB7DEA(IsoParser *parser);
/* hands the parser data read from offset; the bytes it took */
uint32_t SceBeisobmf_D592745E(IsoParser *parser, const uint8_t *data, uint32_t size, int flags, uint64_t offset);
/* runs a query command ("GetBox path ..."); 1 when it found something */
int SceBeisobmf_D158B5D2(IsoParser *parser, const char *command);
/* the last query's result; 0 when there is no parser or no result pointer */
int SceBeisobmf_0A70CE8D(IsoParser *parser, void **result);
}

/* The box kinds the parser reports. */
#define BE_ISOBMF_BOX_PASP	7
#define BE_ISOBMF_BOX_CLAP	8
#define BE_ISOBMF_BOX_AVCC	11
#define BE_ISOBMF_BOX_URL	13
#define BE_ISOBMF_BOX_URN	14
#define BE_ISOBMF_BOX_STTS	35
#define BE_ISOBMF_BOX_CTTS	36
#define BE_ISOBMF_BOX_STSS	37
#define BE_ISOBMF_BOX_STSZ	39
#define BE_ISOBMF_BOX_STSC	40
#define BE_ISOBMF_BOX_STCO	41
#define BE_ISOBMF_BOX_CO64	42
#define BE_ISOBMF_BOX_STZ2	50
#define BE_ISOBMF_BOX_ESDS	82

/* The parser behind an MP4 source: the boxes it finds by path. */
class BeIsobmfDecoder {
public:
	BeIsobmfDecoder();
	virtual ~BeIsobmfDecoder();

	IsoTree *GetBoxTree();
	/* Starts the parser over. */
	int Reset();
	/* The file offset the parser wants its next data from. */
	uint64_t GetNextOffset();
	/* Hands the parser data read from the file at offset; the bytes it took. */
	uint32_t Feed(const uint8_t *data, uint32_t size, int flags, uint64_t offset);
	/* Looks up a box by a "GetBox path ..." command; 1 when the parser found it. */
	int Query(const char *command);
	/* The box the last query found; 0 when there is none. */
	IsoBox *GetQueryResult();
	/* The box's offset in the file; false without a box. */
	static bool GetBoxOffset(IsoBox *box, uint64_t *offset);

private:
	IsoParser *m_parser;
};

/* The field types the parser reports (isobmf_box_getmember_type). */
#define BE_ISOBMF_FIELD_UINT32	8
#define BE_ISOBMF_FIELD_UINT64	10

/* SceBeisobmf_72F99D98: a box the parser has read part of, and one it has read whole. */
#define BE_ISOBMF_BOX_PARTIAL	2
#define BE_ISOBMF_BOX_COMPLETE	3

/* The first child of parent of the given kind; 0 when there is none. */
static inline IsoBox *beIsobmfFindChild(IsoBox *parent, uint32_t kind)
{
	IsoBox *box;

	for (box = SceBeisobmf_35EFA733(parent); box != 0; box = SceBeisobmf_D086C0EC(box)) {
		if (SceBeisobmf_18B99048(box) == kind)
			return box;
	}
	return 0;
}

/* The MPEG-4 descriptor tags of an esds box's ES descriptor. */
#define BE_ISOBMF_ES_DESCRIPTOR_TAG		3
#define BE_ISOBMF_DECODER_CONFIG_TAG		4
#define BE_ISOBMF_DECODER_SPECIFIC_TAG		5

/* The ES descriptor's flags. */
#define BE_ISOBMF_ES_STREAM_DEPENDENCE		0x80
#define BE_ISOBMF_ES_URL			0x40
#define BE_ISOBMF_ES_OCR_STREAM			0x20

/*
 * A descriptor's size: up to available + 1 bytes of seven bits each, the high bit continuing;
 * count receives the number of size bytes read.
 */
static inline uint32_t beIsobmfReadDescriptorSize(const uint8_t *bytes, uint32_t available,
	uint32_t *count)
{
	uint32_t size;
	uint32_t index;

	if (bytes == 0)
		return 0;
	size = 0;
	index = 0;
	do {
		size = (size << 7) | (bytes[index] & 0x7f);
		if (index >= available)
			break;
	} while (bytes[index++] & 0x80);
	*count = index;
	return size;
}

#endif
