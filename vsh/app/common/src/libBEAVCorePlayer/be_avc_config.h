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

	/* The number of picture parameter sets; -1 without a box. */
	int GetPpsCount();
	int GetPpsLength(int index);
	/* The sum of the picture parameter sets' lengths; -1 without a box. */
	int GetPpsTotalLength();
	/* The picture parameter set's NAL unit and its length; 0 when there is none. */
	const uint8_t *GetPps(int index, int *length);

private:
	IsoBox *m_box;
};

#endif
