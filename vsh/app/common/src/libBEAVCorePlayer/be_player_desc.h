/* These descriptor kinds appear in the player registry. The factories and destructors
 * establish their layout and ownership. Field names are inferred from adjacent formats.
 * Only the initialized bytes of the metadata records are known. */
#ifndef BE_PLAYER_DESC_H
#define BE_PLAYER_DESC_H

#include "be_component_desc.h"
#include "be_mem.h"

#define BE_DESC_KIND_AU_EXT_FORMAT 15005
#define BE_DESC_KIND_VIDEO_METADATA 16006
#define BE_DESC_KIND_AUDIO_METADATA 17001
#define BE_DESC_KIND_OWNED_DATA 18000

class BeAuExtFormatData {
public:
	BeAuExtFormatData() : fields(0), sampleRate(0) {}
	virtual ~BeAuExtFormatData() {}

	SceUInt32 fields;
	SceUInt32 sampleRate;
};

class BeVideoMetadataRecord {
public:
	BeVideoMetadataRecord()
	{
		flags = 0;
		bounds[0] = 0;
		bounds[1] = 0;
		bounds[2] = 0;
		bounds[3] = 0;
		colourPrimaries = 0xff;
		transferCharacteristics = 0xff;
		matrixCoefficients = 0xff;
		size = 0;
		payload[0] = 0;
		pts = (SceUInt64)-1;
	}

	SceUInt32 flags;
	SceUInt16 bounds[4];
	SceUInt8 colourPrimaries;
	SceUInt8 transferCharacteristics;
	SceUInt8 matrixCoefficients;
	SceUInt32 size;
	SceUInt8 payload[132];
	SceUInt64 pts;
	SceUInt8 extension[8];
};

class BeVideoMetadataSet {
public:
	BeVideoMetadataSet() : count(0) {}
	virtual ~BeVideoMetadataSet() {}

	SceUInt8 count;
	BeVideoMetadataRecord records[2];
};

class BeAudioMetadata {
public:
	BeAudioMetadata() : size(0) { payload[0] = 0; }
	virtual ~BeAudioMetadata() {}

	SceUInt32 size;
	SceUInt8 payload[28];
};

class BeOwnedData {
public:
	BeOwnedData() : data(0), size(0) {}
	virtual ~BeOwnedData()
	{
		if (data) {
			beFree(data);
			data = 0;
		}
	}

	void *data;
	SceSize size;
};

class BeAuExtFormatDesc : public BeComponentDesc {
public:
	BeAuExtFormatDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_AU_EXT_FORMAT;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeAuExtFormatData m_data;
};

class BeVideoMetadataDesc : public BeComponentDesc {
public:
	BeVideoMetadataDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_VIDEO_METADATA;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeVideoMetadataSet m_data;
};

class BeAudioMetadataDesc : public BeComponentDesc {
public:
	BeAudioMetadataDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_AUDIO_METADATA;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeAudioMetadata m_data;
};

class BeOwnedDesc : public BeComponentDesc {
public:
	BeOwnedDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_OWNED_DATA;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeOwnedData m_data;
};

#endif
