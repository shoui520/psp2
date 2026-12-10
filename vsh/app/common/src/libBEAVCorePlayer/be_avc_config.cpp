/*
 * An MP4 video track's AVC decoder configuration, read from its avcC box.
 */
#include "be_avc_config.h"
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
		g_beOsClib.snprintf(name, sizeof(name), "sequenceParameterSetLength_%d", index);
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
		g_beOsClib.snprintf(name, sizeof(name), "sequenceParameterSetNALUnit_%d", index);
		if (SceBeisobmf_B0208E0C(m_box, name) != 0) {
			*length = GetSpsLength(index);
			return (const uint8_t *)SceBeisobmf_B0208E0C(m_box, name);
		}
	}
	return 0;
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
		g_beOsClib.snprintf(name, sizeof(name), "PictureParameterSetLength_%d", index);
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
		g_beOsClib.snprintf(name, sizeof(name), "PictureParameterSetNALUnit_%d", index);
		if (SceBeisobmf_B0208E0C(m_box, name) != 0) {
			*length = GetPpsLength(index);
			return (const uint8_t *)SceBeisobmf_B0208E0C(m_box, name);
		}
	}
	return 0;
}
