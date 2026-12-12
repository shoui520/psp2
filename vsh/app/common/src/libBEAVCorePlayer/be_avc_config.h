/*
 * An MP4 video track's AVC decoder configuration (its avcC box): the level, the NAL length size
 * and the sequence and picture parameter sets the box carries.
 *
 * The class and method names are ours: Sony's binary carries none.
 */
#ifndef BE_AVC_CONFIG_H
#define BE_AVC_CONFIG_H

#include <stdint.h>
#include "be_isobmf.h"

/* The level the configuration reports when the box has none (3.1). */
#define BE_AVC_CONFIG_DEFAULT_LEVEL	31

/* The size of the field names the parameter sets are read by. */
#define BE_AVC_CONFIG_FIELD_NAME_SIZE	40

/* GetProfileClass: what keeps the stream from being decoded, if anything. */
#define BE_AVC_CONFIG_SUPPORTED		0
#define BE_AVC_CONFIG_BAD_PROFILE	1	/* not Baseline, Main or High */
#define BE_AVC_CONFIG_BAD_WIDTH		2
#define BE_AVC_CONFIG_BAD_HEIGHT	3

/* profile_idc */
#define BE_AVC_PROFILE_BASELINE		66
#define BE_AVC_PROFILE_MAIN		77
#define BE_AVC_PROFILE_HIGH		100

/* The picture sizes the player decodes, in macroblocks less one: 64x64 to 1280x720. */
#define BE_AVC_CONFIG_MIN_MBS_MINUS1			3
#define BE_AVC_CONFIG_MAX_WIDTH_MBS_MINUS1		79
#define BE_AVC_CONFIG_MAX_HEIGHT_MAP_UNITS_MINUS1	44

class BeAvcConfig {
public:
	BeAvcConfig();
	/* The configuration of box; one without a box when box is no avcC box. */
	BeAvcConfig(IsoBox *box);
	virtual ~BeAvcConfig();

	/* Takes box when it is an avcC box. */
	bool SetBox(IsoBox *box);

	int GetLevel();
	/* The size of the NAL unit length fields; -1 without a box. */
	int GetNalLengthSize();

	/* The number of sequence parameter sets; -1 without a box. */
	int GetSpsCount();
	int GetSpsLength(int index);
	/* The sum of the sequence parameter sets' lengths; -1 without a box. */
	int GetSpsTotalLength();
	/* The sequence parameter set's NAL unit and its length; 0 when there is none. */
	const uint8_t *GetSps(int index, int *length);
	/*
	 * The frames the decoder must hold for the sequence parameter set: the VUI's
	 * bitstream restriction value Sony reads (see the definition), else
	 * max_num_ref_frames, else -1. Nothing calls these.
	 */
	int GetDpbFrames(int index, int *refFrames, int *dpbFrames);
	/* The most any of the sequence parameter sets needs, or -1. */
	int GetMaxDpbFrames();

	/* The number of picture parameter sets; -1 without a box. */
	int GetPpsCount();
	int GetPpsLength(int index);
	/* The sum of the picture parameter sets' lengths; -1 without a box. */
	int GetPpsTotalLength();
	/* The picture parameter set's NAL unit and its length; 0 when there is none. */
	const uint8_t *GetPps(int index, int *length);
	/* Whether the player can decode the sequence parameter sets: BE_AVC_CONFIG_* */
	int GetProfileClass();

private:
	IsoBox *m_box;
};

#endif
