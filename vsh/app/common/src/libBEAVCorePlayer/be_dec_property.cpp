/*
 * The video and audio decoders' format properties.
 */
#include "be_codec_property.h"

BeVdecPixelTypeProperty::~BeVdecPixelTypeProperty()
{
	Clear();
}

BeVdecPixelTypeProperty::BeVdecPixelTypeProperty()
{
	m_name = "vdec-pixeltype";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeVdecPixelTypeProperty::SetSupported()
{
	BePropertyValue values[4];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 0;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 8;
	values[2].type = BE_PROPERTY_TYPE_UINT32;
	values[2].value.uint32Value = 16;
	values[3].type = BE_PROPERTY_TYPE_UINT32;
	values[3].value.uint32Value = 32;
	return BeProperty::Set("vdec-pixeltype", BE_PROPERTY_KIND_LIST, values, 4);
}

bool BeVdecPixelTypeProperty::Set(uint32_t pixelType)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = pixelType;
	return BeProperty::Set("vdec-pixeltype", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeVdecMaxFrameRateProperty::~BeVdecMaxFrameRateProperty()
{
	Clear();
}

BeVdecMaxFrameRateProperty::BeVdecMaxFrameRateProperty()
{
	m_name = "vdec-max-frate";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeVdecMaxFrameRateProperty::SetSupported()
{
	BePropertyValue values[13];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 0;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 23976;
	values[2].type = BE_PROPERTY_TYPE_UINT32;
	values[2].value.uint32Value = 25000;
	values[3].type = BE_PROPERTY_TYPE_UINT32;
	values[3].value.uint32Value = 29970;
	values[4].type = BE_PROPERTY_TYPE_UINT32;
	values[4].value.uint32Value = 29971;
	values[5].type = BE_PROPERTY_TYPE_UINT32;
	values[5].value.uint32Value = 30000;
	values[6].type = BE_PROPERTY_TYPE_UINT32;
	values[6].value.uint32Value = 30001;
	values[7].type = BE_PROPERTY_TYPE_UINT32;
	values[7].value.uint32Value = 50000;
	values[8].type = BE_PROPERTY_TYPE_UINT32;
	values[8].value.uint32Value = 50001;
	values[9].type = BE_PROPERTY_TYPE_UINT32;
	values[9].value.uint32Value = 59970;
	values[10].type = BE_PROPERTY_TYPE_UINT32;
	values[10].value.uint32Value = 59971;
	values[11].type = BE_PROPERTY_TYPE_UINT32;
	values[11].value.uint32Value = 60000;
	values[12].type = BE_PROPERTY_TYPE_UINT32;
	values[12].value.uint32Value = 60001;
	return BeProperty::Set("vdec-max-frate", BE_PROPERTY_KIND_LIST, values, 13);
}

bool BeVdecMaxFrameRateProperty::Set(uint32_t frameRate)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = frameRate;
	return BeProperty::Set("vdec-max-frate", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAudioChannelCountProperty::~BeAudioChannelCountProperty()
{
	Clear();
}

BeAudioChannelCountProperty::BeAudioChannelCountProperty()
{
	m_name = "a-chcnt";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAudioChannelCountProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 1;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 2;
	return BeProperty::Set("a-chcnt", BE_PROPERTY_KIND_LIST, values, 2);
}

bool BeAudioChannelCountProperty::Set(uint32_t channelCount)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = channelCount;
	return BeProperty::Set("a-chcnt", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAudioSampleRateProperty::~BeAudioSampleRateProperty()
{
	Clear();
}

BeAudioSampleRateProperty::BeAudioSampleRateProperty()
{
	m_name = "a-smplrate";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAudioSampleRateProperty::SetSupported()
{
	BePropertyValue values[9];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 8000;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 11025;
	values[2].type = BE_PROPERTY_TYPE_UINT32;
	values[2].value.uint32Value = 12000;
	values[3].type = BE_PROPERTY_TYPE_UINT32;
	values[3].value.uint32Value = 16000;
	values[4].type = BE_PROPERTY_TYPE_UINT32;
	values[4].value.uint32Value = 22050;
	values[5].type = BE_PROPERTY_TYPE_UINT32;
	values[5].value.uint32Value = 24000;
	values[6].type = BE_PROPERTY_TYPE_UINT32;
	values[6].value.uint32Value = 32000;
	values[7].type = BE_PROPERTY_TYPE_UINT32;
	values[7].value.uint32Value = 44100;
	values[8].type = BE_PROPERTY_TYPE_UINT32;
	values[8].value.uint32Value = 48000;
	return BeProperty::Set("a-smplrate", BE_PROPERTY_KIND_LIST, values, 9);
}

bool BeAudioSampleRateProperty::Set(uint32_t sampleRate)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = sampleRate;
	return BeProperty::Set("a-smplrate", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAudioSampleSizeProperty::~BeAudioSampleSizeProperty()
{
	Clear();
}

BeAudioSampleSizeProperty::BeAudioSampleSizeProperty()
{
	m_name = "a-smplsize";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAudioSampleSizeProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = 16;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = 32;
	return BeProperty::Set("a-smplsize", BE_PROPERTY_KIND_LIST, values, 2);
}

bool BeAudioSampleSizeProperty::Set(uint32_t sampleSize)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = sampleSize;
	return BeProperty::Set("a-smplsize", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAudioBitstreamBypassProperty::~BeAudioBitstreamBypassProperty()
{
	Clear();
}

BeAudioBitstreamBypassProperty::BeAudioBitstreamBypassProperty()
{
	m_name = "a-bs-bypass";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAudioBitstreamBypassProperty::Accepts(BeProperty *other)
{
	if (!other->IsSameName(this))
		return false;
	if (!IsValid() || !other->IsValid())
		return false;
	if (m_kind != BE_PROPERTY_KIND_VALUE || other->GetKind() != BE_PROPERTY_KIND_VALUE)
		return false;
	if (m_values.Get(0)->type != BE_PROPERTY_TYPE_UINT32)
		return false;
	return m_values.Get(0)->type == other->GetValue(0)->type;
}

bool BeAudioBitstreamBypassProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = 0;
	return BeProperty::Set("a-bs-bypass", BE_PROPERTY_KIND_VALUE, &value, 1);
}

bool BeAudioBitstreamBypassProperty::Set(uint32_t bypass)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = bypass;
	return BeProperty::Set("a-bs-bypass", BE_PROPERTY_KIND_VALUE, &value, 1);
}
