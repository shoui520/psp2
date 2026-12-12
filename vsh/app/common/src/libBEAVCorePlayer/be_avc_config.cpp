/*
 * An MP4 video track's AVC decoder configuration, read from its avcC box.
 */
#include "be_avc_config.h"
#include "be_bit_reader.h"
#include "be_os.h"

BeAvcConfig::BeAvcConfig()
{
	m_box = 0;
}

bool BeAvcConfig::SetBox(IsoBox *box)
{
	if (box == 0 || SceBeisobmf_18B99048(box) != BE_ISOBMF_BOX_AVCC)
		return false;
	m_box = box;
	return true;
}

BeAvcConfig::BeAvcConfig(IsoBox *box)
{
	SetBox(box);
}

BeAvcConfig::~BeAvcConfig()
{
	m_box = 0;
}

int BeAvcConfig::GetLevel()
{
	if (m_box != 0 && SceBeisobmf_B0208E0C(m_box, "AVCLevelIndication") != 0)
		return *(uint8_t *)SceBeisobmf_B0208E0C(m_box, "AVCLevelIndication");
	return BE_AVC_CONFIG_DEFAULT_LEVEL;
}

int BeAvcConfig::GetNalLengthSize()
{
	if (m_box != 0 && SceBeisobmf_B0208E0C(m_box, "reserved_lengthSizeMinuxOne") != 0)
		return (*(uint8_t *)SceBeisobmf_B0208E0C(m_box, "reserved_lengthSizeMinuxOne") & 3) + 1;
	return -1;
}

int BeAvcConfig::GetSpsCount()
{
	if (m_box != 0 && SceBeisobmf_B0208E0C(m_box, "reserved_numOfSequenceParameterSets") != 0)
		return *(uint8_t *)SceBeisobmf_B0208E0C(m_box, "reserved_numOfSequenceParameterSets") & 0x1f;
	return -1;
}

int BeAvcConfig::GetSpsLength(int index)
{
	char name[BE_AVC_CONFIG_FIELD_NAME_SIZE];
	int count;

	count = GetSpsCount();
	if (m_box != 0 && count > 0 && index >= 0 && index < count) {
		g_beClibSnprintf(name, sizeof(name), "sequenceParameterSetLength_%d", index);
		if (SceBeisobmf_B0208E0C(m_box, name) != 0)
			return *(uint16_t *)SceBeisobmf_B0208E0C(m_box, name);
	}
	return 0;
}

int BeAvcConfig::GetSpsTotalLength()
{
	int count;
	int total;
	int index;

	if (m_box == 0 || SceBeisobmf_B0208E0C(m_box, "reserved_numOfSequenceParameterSets") == 0)
		return -1;
	count = *(uint8_t *)SceBeisobmf_B0208E0C(m_box, "reserved_numOfSequenceParameterSets") & 0x1f;
	total = 0;
	for (index = 0; index < count; index++)
		total += GetSpsLength(index);
	return total;
}

const uint8_t *BeAvcConfig::GetSps(int index, int *length)
{
	char name[BE_AVC_CONFIG_FIELD_NAME_SIZE];
	int count;

	count = GetSpsCount();
	*length = 0;
	if (m_box != 0 && count > 0 && index >= 0 && index < count) {
		g_beClibSnprintf(name, sizeof(name), "sequenceParameterSetNALUnit_%d", index);
		if (SceBeisobmf_B0208E0C(m_box, name) != 0) {
			*length = GetSpsLength(index);
			return (const uint8_t *)SceBeisobmf_B0208E0C(m_box, name);
		}
	}
	return 0;
}

/* Skips a VUI's hrd_parameters(). */
static inline __attribute__((always_inline)) void beAvcConfigSkipHrd(BeBitReader &bits)
{
	int count;
	int index;

	count = bits.ReadUe();		/* cpb_cnt_minus1 */
	bits.Skip(8);			/* bit_rate_scale, cpb_size_scale */
	for (index = 0; index <= count; index++) {
		bits.ReadUe();		/* bit_rate_value_minus1 */
		bits.ReadUe();		/* cpb_size_value_minus1 */
		bits.Skip(1);		/* cbr_flag */
	}
	bits.Skip(20);			/* the delay lengths and time_offset_length */
}

int BeAvcConfig::GetDpbFrames(int index, int *refFrames, int *dpbFrames)
{
	const uint8_t *sps;
	uint32_t profile;
	uint32_t pocType;
	uint32_t cycle;
	bool nalHrd;
	bool vclHrd;
	int length;
	int list;
	int entry;
	int frames;

	sps = GetSps(index, &length);
	*dpbFrames = -1;
	*refFrames = -1;
	frames = -1;
	if (sps != 0 && length > 1) {
		BeBitReader bits(sps + 1, length - 1);

		profile = bits.Read(8);
		bits.Skip(8);		/* the constraint flags */
		bits.Read(8);		/* level_idc */
		bits.ReadUe();		/* seq_parameter_set_id */
		/* Sony's list of the profiles with the chroma format fields */
		if (profile == 80 || profile == 81 || profile == 82 || profile == 83 ||
		    profile == BE_AVC_PROFILE_HIGH) {
			bits.ReadUe();	/* chroma_format_idc */
			bits.ReadUe();	/* bit_depth_luma_minus8 */
			bits.ReadUe();	/* bit_depth_chroma_minus8 */
			bits.Skip(1);	/* qpprime_y_zero_transform_bypass_flag */
			if (bits.Read(1)) {
				for (list = 0; list < 8; list++) {
					if (!bits.Read(1))
						continue;
					if (list >= 6) {
						for (entry = 0; entry < 64; entry++)
							bits.ReadUe();
					} else {
						for (entry = 0; entry < 16; entry++)
							bits.ReadUe();
					}
				}
			}
		}
		bits.ReadUe();		/* log2_max_frame_num_minus4 */
		pocType = bits.ReadUe();
		if (pocType == 0) {
			bits.ReadUe();	/* log2_max_pic_order_cnt_lsb_minus4 */
		} else if (pocType == 1) {
			bits.Skip(1);	/* delta_pic_order_always_zero_flag */
			bits.ReadUe();	/* offset_for_non_ref_pic */
			bits.ReadUe();	/* offset_for_top_to_bottom_field */
			cycle = bits.ReadUe();
			for (entry = 0; entry < (int)cycle; entry++)
				bits.ReadUe();
		}
		*refFrames = bits.ReadUe();	/* max_num_ref_frames */
		bits.Skip(1);		/* gaps_in_frame_num_value_allowed_flag */
		bits.ReadUe();		/* pic_width_in_mbs_minus1 */
		bits.ReadUe();		/* pic_height_in_map_units_minus1 */
		if (!bits.Read(1))	/* frame_mbs_only_flag */
			bits.Skip(1);	/* mb_adaptive_frame_field_flag */
		bits.Skip(1);		/* direct_8x8_inference_flag */
		if (bits.Read(1)) {	/* frame_cropping_flag */
			bits.ReadUe();
			bits.ReadUe();
			bits.ReadUe();
			bits.ReadUe();
		}
		if (bits.Read(1)) {	/* vui_parameters_present_flag */
			if (bits.Read(1) && bits.Read(8) == 255)	/* Extended_SAR */
				bits.Skip(32);
			if (bits.Read(1))	/* overscan_info_present_flag */
				bits.Skip(1);
			if (bits.Read(1)) {	/* video_signal_type_present_flag */
				bits.Skip(4);
				if (bits.Read(1))
					bits.Skip(24);
			}
			if (bits.Read(1)) {	/* chroma_loc_info_present_flag */
				bits.ReadUe();
				bits.ReadUe();
			}
			if (bits.Read(1))	/* timing_info_present_flag */
				bits.Skip(65);
			nalHrd = bits.Read(1) != 0;
			if (nalHrd)
				beAvcConfigSkipHrd(bits);
			vclHrd = bits.Read(1) != 0;
			if (vclHrd)
				beAvcConfigSkipHrd(bits);
			if (nalHrd || vclHrd)
				bits.Skip(1);	/* low_delay_hrd_flag */
			bits.Skip(1);		/* pic_struct_present_flag */
			/*
			 * Sony skips one Exp-Golomb field fewer than the syntax has, so the value
			 * taken is max_num_reorder_frames, not max_dec_frame_buffering.
			 */
			if (bits.Read(1)) {	/* bitstream_restriction_flag */
				bits.Skip(1);
				bits.ReadUe();	/* max_bytes_per_pic_denom */
				bits.ReadUe();	/* max_bits_per_mb_denom */
				bits.ReadUe();	/* log2_max_mv_length_horizontal */
				bits.ReadUe();	/* log2_max_mv_length_vertical */
				*dpbFrames = bits.ReadUe();
			}
		}
		if (*dpbFrames >= 0)
			frames = *dpbFrames;
		else if (*refFrames >= 0)
			frames = *refFrames;
	}
	return frames;
}

int BeAvcConfig::GetMaxDpbFrames()
{
	int refFrames;
	int dpbFrames;
	int count;
	int frames;
	int index;

	count = GetSpsCount();
	frames = -1;
	for (index = 0; index < count; index++) {
		int spsFrames = GetDpbFrames(index, &refFrames, &dpbFrames);

		if (spsFrames > frames)
			frames = spsFrames;
	}
	return frames;
}

int BeAvcConfig::GetPpsCount()
{
	if (m_box != 0 && SceBeisobmf_B0208E0C(m_box, "numOfPictureParameterSets") != 0)
		return *(uint8_t *)SceBeisobmf_B0208E0C(m_box, "numOfPictureParameterSets");
	return -1;
}

int BeAvcConfig::GetPpsLength(int index)
{
	char name[BE_AVC_CONFIG_FIELD_NAME_SIZE];
	int count;

	count = GetPpsCount();
	if (m_box != 0 && count > 0 && index >= 0 && index < count) {
		g_beClibSnprintf(name, sizeof(name), "PictureParameterSetLength_%d", index);
		if (SceBeisobmf_B0208E0C(m_box, name) != 0)
			return *(uint16_t *)SceBeisobmf_B0208E0C(m_box, name);
	}
	return 0;
}

int BeAvcConfig::GetPpsTotalLength()
{
	int count;
	int total;
	int index;

	if (m_box == 0 || SceBeisobmf_B0208E0C(m_box, "numOfPictureParameterSets") == 0)
		return -1;
	count = *(uint8_t *)SceBeisobmf_B0208E0C(m_box, "numOfPictureParameterSets");
	total = 0;
	for (index = 0; index < count; index++)
		total += GetPpsLength(index);
	return total;
}

const uint8_t *BeAvcConfig::GetPps(int index, int *length)
{
	char name[BE_AVC_CONFIG_FIELD_NAME_SIZE];
	int count;

	count = GetPpsCount();
	*length = 0;
	if (m_box != 0 && count > 0 && index >= 0 && index < count) {
		g_beClibSnprintf(name, sizeof(name), "PictureParameterSetNALUnit_%d", index);
		if (SceBeisobmf_B0208E0C(m_box, name) != 0) {
			*length = GetPpsLength(index);
			return (const uint8_t *)SceBeisobmf_B0208E0C(m_box, name);
		}
	}
	return 0;
}

int BeAvcConfig::GetProfileClass()
{
	const uint8_t *sps;
	uint32_t profile;
	uint32_t pocType;
	uint32_t cycle;
	int widthInMbs;
	int heightInMapUnits;
	int length;
	int count;
	int index;
	int list;
	int entry;

	/* Sony counts the sequence parameter sets with the picture parameter sets' count */
	count = GetPpsCount();
	if (m_box == 0 || count <= 0)
		return BE_AVC_CONFIG_SUPPORTED;
	index = 0;
	for (;;) {
		sps = GetSps(index, &length);
		widthInMbs = -1;
		heightInMapUnits = -1;
		if (sps != 0 && length > 1) {
			BeBitReader bits(sps + 1, length - 1);

			profile = bits.Read(8);
			if (profile != BE_AVC_PROFILE_BASELINE && profile != BE_AVC_PROFILE_MAIN &&
			    profile != BE_AVC_PROFILE_HIGH)
				return BE_AVC_CONFIG_BAD_PROFILE;
			bits.Skip(8);		/* the constraint flags */
			bits.Read(8);		/* level_idc */
			bits.ReadUe();		/* seq_parameter_set_id */
			if (profile == BE_AVC_PROFILE_HIGH) {
				bits.ReadUe();	/* chroma_format_idc */
				bits.ReadUe();	/* bit_depth_luma_minus8 */
				bits.ReadUe();	/* bit_depth_chroma_minus8 */
				bits.Skip(1);	/* qpprime_y_zero_transform_bypass_flag */
				if (bits.Read(1)) {
					for (list = 0; list < 8; list++) {
						if (!bits.Read(1))
							continue;
						if (list < 6) {
							for (entry = 0; entry < 16; entry++)
								bits.ReadUe();
						} else {
							for (entry = 0; entry < 64; entry++)
								bits.ReadUe();
						}
					}
				}
			}
			bits.ReadUe();		/* log2_max_frame_num_minus4 */
			pocType = bits.ReadUe();
			if (pocType == 0) {
				bits.ReadUe();	/* log2_max_pic_order_cnt_lsb_minus4 */
			} else if (pocType == 1) {
				bits.Skip(1);	/* delta_pic_order_always_zero_flag */
				bits.ReadUe();	/* offset_for_non_ref_pic */
				bits.ReadUe();	/* offset_for_top_to_bottom_field */
				cycle = bits.ReadUe();
				if (cycle >= 256)
					cycle = 0;
				for (entry = 0; entry < (int)cycle; entry++)
					bits.ReadUe();
			}
			bits.ReadUe();		/* max_num_ref_frames */
			bits.Skip(1);		/* gaps_in_frame_num_value_allowed_flag */
			widthInMbs = bits.ReadUe();
			heightInMapUnits = bits.ReadUe();
		}
		if (widthInMbs < BE_AVC_CONFIG_MIN_MBS_MINUS1 || widthInMbs > BE_AVC_CONFIG_MAX_WIDTH_MBS_MINUS1)
			return BE_AVC_CONFIG_BAD_WIDTH;
		if (heightInMapUnits < BE_AVC_CONFIG_MIN_MBS_MINUS1 ||
		    heightInMapUnits > BE_AVC_CONFIG_MAX_HEIGHT_MAP_UNITS_MINUS1)
			return BE_AVC_CONFIG_BAD_HEIGHT;
		if (++index >= count)
			return BE_AVC_CONFIG_SUPPORTED;
	}
}
