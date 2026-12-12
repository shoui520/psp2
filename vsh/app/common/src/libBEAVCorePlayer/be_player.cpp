#include "be_avc_parser.h"
#include "be_log.h"
#include "be_aacdec.h"
#include "be_adec.h"
#include "be_aframebuf.h"
#include "be_au_desc.h"
#include "be_aubuf.h"
#include "be_auman.h"
#include "be_avcdec.h"
#include "be_avstream_desc.h"
#include "be_avsync.h"
#include "be_cc_component.h"
#include "be_component_desc.h"
#include "be_component_info.h"
#include "be_isobmfdec.h"
#include "be_istreamsrc.h"
#include "be_ls_stream.h"
#include "be_mp3dec.h"
#include "be_object_manager.h"
#include "be_parser_registry.h"
#include "be_pgdn_mp4_stream.h"
#include "be_plugin.h"
#include "be_ringbuf.h"
#include "be_stream_kind.h"
#include "be_au_ticket.h"
#include "be_tsdec.h"
#include "be_tsidx_adapter.h"
#include "be_tsidx_stream.h"
#include "be_vdec.h"
#include "be_vframebuf.h"
#include "be_passthrough.h"
#include "be_player.h"
#include "be_player_desc.h"

template<class Desc, int Kind>
BeObject *beCreateDesc(int kind)
{
	if (kind != Kind)
		return 0;
	return new Desc;
}

class BeUseboundParser : public BeMediaParser {
public:
	BeUseboundParser() : m_started(false)
	{
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual void Reset(const BeFrameParserOption *option)
	{
		m_started = false;
	}

	virtual int Parse(BeMediaFrame *frame, bool final)
	{
		if (!final)
			return 1;
		if (!m_started && frame->type != BE_FRAME_INTRA)
			return -1;
		m_started = true;
		return 0;
	}

	static BeNamedObject *Create(int kind, SceUInt64 tag)
	{
		if (!beIsValidStreamKind(kind) || tag != BE_PLUGIN_TAG_USEBOUND)
			return 0;
		return new BeUseboundParser;
	}

private:
	bool m_started;
};

template<class Parser, int Kind, SceUInt64 Tag>
BeNamedObject *beCreateFrameParser(int kind, SceUInt64 tag)
{
	if (kind != Kind || tag != Tag)
		return 0;
	return new Parser;
}

template<class Parser, int Kind>
BeNamedObject *beCreateVideoUnitParser(int kind, SceUInt64 tag)
{
	if (kind != Kind || (tag != BE_PLUGIN_TAG_MP4MDAT && tag != BE_PLUGIN_TAG_USEBOUND))
		return 0;
	return new Parser;
}

inline BeNamedObject *beCreateMp3FrameParser(int kind, SceUInt64 tag)
{
	if ((kind != 10005 && kind != BE_STREAM_KIND_M2BC && kind != BE_STREAM_KIND_MP3) ||
	    tag != BE_PLUGIN_TAG_IGNBOUND)
		return 0;
	return new BeMp3FrameParser;
}

bool bePlayerInit()
{
#if defined(FW_TYPE_TOOL)
	const char *buildTime = "07:15:41";
#else
	const char *buildTime = "07:14:59";
#endif
	beLog(1, "[BECore] \x1b[34m-= BEAVCorePlayer build %s %s =-\x1b[0m\n", "Mar 17 2017", buildTime);
	beObjectManagerInit(0);
	beComponentRegistryCreate();
	beParserRegistryCreate();
	bePluginRegistryCreate();
	beComponentDescRegistryCreate();
	beStreamKindTableCreate();
	beComponentInfoRegistryCreate();
	beStreamInit();
	beAuTicketTableCreate();

	BeStreamKindTable *kinds = g_beStreamKindTable;
	if (!kinds && beStreamKindTableCreate())
		kinds = g_beStreamKindTable;
	if (kinds) {
		kinds->Register(4, BE_KIND_AVCDEC, BE_STREAM_KIND_CATEGORY_SOURCE);
		kinds->Register(2, BE_KIND_M2VDEC, BE_STREAM_KIND_CATEGORY_SOURCE);
		kinds->Register(BE_STREAM_KIND_AAC, BE_KIND_AACDEC, BE_STREAM_KIND_CATEGORY_DEMUX);
		kinds->Register(BE_STREAM_KIND_AC3, BE_KIND_AC3DEC, BE_STREAM_KIND_CATEGORY_DEMUX);
		kinds->Register(10005, BE_KIND_MP3DEC, BE_STREAM_KIND_CATEGORY_DEMUX);
		kinds->Register(BE_STREAM_KIND_M2BC, BE_KIND_MP3DEC, BE_STREAM_KIND_CATEGORY_DEMUX);
		kinds->Register(BE_STREAM_KIND_MP3, BE_KIND_MP3DEC, BE_STREAM_KIND_CATEGORY_DEMUX);
		kinds->Register(BE_STREAM_KIND_DDP, BE_KIND_DDPDEC, BE_STREAM_KIND_CATEGORY_DEMUX);
	}

	BePluginRegistry *plugins = g_bePluginRegistry;
	if (!plugins && bePluginRegistryCreate())
		plugins = g_bePluginRegistry;
	if (plugins) {
		BePluginCreator use = BeUseboundPlugin::Create;
		BePluginCreator ignore = BeIgnboundPlugin::Create;
		plugins->Register(4, BE_PLUGIN_TAG_MP4MDAT, BeAvcBsfPlugin::Create);
		plugins->Register(BE_PLUGIN_ANY_SOURCE, BE_PLUGIN_TAG_USEBOUND, use);
		plugins->Register(BE_PLUGIN_ANY_DEMUX, BE_PLUGIN_TAG_USEBOUND, use);
		plugins->Register(BE_PLUGIN_ANY_SOURCE, BE_PLUGIN_TAG_IGNBOUND, ignore);
		plugins->Register(BE_PLUGIN_ANY_DEMUX, BE_PLUGIN_TAG_IGNBOUND, ignore);
		plugins->Register(BE_PLUGIN_ANY_SOURCE, BE_PLUGIN_TAG_MP4MDAT, use);
		plugins->Register(BE_PLUGIN_ANY_DEMUX, BE_PLUGIN_TAG_MP4MDAT, use);
	}

	BeComponentDescRegistry *descs = g_beComponentDescRegistry;
	if (!descs)
		descs = beComponentDescRegistryCreate();
	if (descs) {
		descs->Register(BE_DESC_KIND_AVSTREAM, beCreateDesc<BeAvStreamPayloadDesc<BE_DESC_KIND_AVSTREAM>, BE_DESC_KIND_AVSTREAM>);
		descs->Register(BE_DESC_KIND_AVSTREAM_END, beCreateDesc<BeAvStreamPayloadDesc<BE_DESC_KIND_AVSTREAM_END>, BE_DESC_KIND_AVSTREAM_END>);
		descs->Register(BE_DESC_KIND_AU, beCreateDesc<BeAuDesc, BE_DESC_KIND_AU>);
		descs->Register(BE_DESC_KIND_AU_PICTURE, beCreateDesc<BeAuPictureDesc, BE_DESC_KIND_AU_PICTURE>);
		descs->Register(BE_DESC_KIND_AU_AUDIO_FORMAT, beCreateDesc<BeAuAudioFormatDesc, BE_DESC_KIND_AU_AUDIO_FORMAT>);
		descs->Register(BE_DESC_KIND_AU_MP3_FORMAT, beCreateDesc<BeAuMp3FormatDesc, BE_DESC_KIND_AU_MP3_FORMAT>);
		descs->Register(BE_DESC_KIND_AU_AC3_FORMAT, beCreateDesc<BeAuAc3FormatDesc, BE_DESC_KIND_AU_AC3_FORMAT>);
		descs->Register(BE_DESC_KIND_AU_EXT_FORMAT, beCreateDesc<BeAuExtFormatDesc, BE_DESC_KIND_AU_EXT_FORMAT>);
		descs->Register(BE_DESC_KIND_AU_SEQUENCE, beCreateDesc<BeAuSequenceDesc, BE_DESC_KIND_AU_SEQUENCE>);
		descs->Register(BE_DESC_KIND_AU_FIRST, beCreateDesc<BeAuFirstDesc, BE_DESC_KIND_AU_FIRST>);
		descs->Register(BE_DESC_KIND_VFRAME, beCreateDesc<BeVideoFrameDesc, BE_DESC_KIND_VFRAME>);
		descs->Register(BE_DESC_KIND_VFRAME_SIZE, beCreateDesc<BeVframeSizeDesc, BE_DESC_KIND_VFRAME_SIZE>);
		descs->Register(BE_DESC_KIND_VFRAME_SIGNAL, beCreateDesc<BeVideoSignalDesc, BE_DESC_KIND_VFRAME_SIGNAL>);
		descs->Register(BE_DESC_KIND_VFRAME_FIELDS, beCreateDesc<BeVideoFieldsDesc, BE_DESC_KIND_VFRAME_FIELDS>);
		descs->Register(BE_DESC_KIND_AU_VIDEO_SIZE, beCreateDesc<BeAuVideoSizeDesc, BE_DESC_KIND_AU_VIDEO_SIZE>);
		descs->Register(BE_DESC_KIND_VFRAME_CROP, beCreateDesc<BeVideoCropDesc, BE_DESC_KIND_VFRAME_CROP>);
		descs->Register(BE_DESC_KIND_VIDEO_METADATA, beCreateDesc<BeVideoMetadataDesc, BE_DESC_KIND_VIDEO_METADATA>);
		descs->Register(BE_DESC_KIND_AU_CODEC_CONFIG, beCreateDesc<BeAuCodecConfigDesc, BE_DESC_KIND_AU_CODEC_CONFIG>);
		descs->Register(BE_DESC_KIND_AFRAME, beCreateDesc<BeAudioFrameDesc, BE_DESC_KIND_AFRAME>);
		descs->Register(BE_DESC_KIND_AUDIO_METADATA, beCreateDesc<BeAudioMetadataDesc, BE_DESC_KIND_AUDIO_METADATA>);
		descs->Register(BE_DESC_KIND_OWNED_DATA, beCreateDesc<BeOwnedDesc, BE_DESC_KIND_OWNED_DATA>);
		descs->Register(BE_DESC_KIND_VFRAME_REPEAT, beCreateDesc<BeVframeRepeatDesc, BE_DESC_KIND_VFRAME_REPEAT>);
		descs->Register(BE_DESC_KIND_CC_DATA, beCreateDesc<BeCcDataRefDesc, BE_DESC_KIND_CC_DATA>);
	}

	beParserRegister(BE_STREAM_KIND_CATEGORY_SOURCE, BE_PLUGIN_TAG_USEBOUND, BeUseboundParser::Create);
	beParserRegister(BE_STREAM_KIND_CATEGORY_DEMUX, BE_PLUGIN_TAG_USEBOUND, BeUseboundParser::Create);
	beParserRegister(4, BE_PLUGIN_TAG_USEBOUND, beCreateVideoUnitParser<BeAvcUnitParser, 4>);
	beParserRegister(2, BE_PLUGIN_TAG_USEBOUND, beCreateVideoUnitParser<BeMpegVideoUnitParser, 2>);
	beParserRegister(4, BE_PLUGIN_TAG_IGNBOUND, beCreateFrameParser<BeAvcFrameParser, 4, BE_PLUGIN_TAG_IGNBOUND>);
	beParserRegister(BE_STREAM_KIND_AAC, BE_PLUGIN_TAG_IGNBOUND, beCreateFrameParser<BeAacFrameParser, BE_STREAM_KIND_AAC, BE_PLUGIN_TAG_IGNBOUND>);
	beParserRegister(10005, BE_PLUGIN_TAG_IGNBOUND, beCreateMp3FrameParser);
	beParserRegister(BE_STREAM_KIND_M2BC, BE_PLUGIN_TAG_IGNBOUND, beCreateMp3FrameParser);
	beParserRegister(BE_STREAM_KIND_MP3, BE_PLUGIN_TAG_IGNBOUND, beCreateMp3FrameParser);
	beParserRegister(BE_STREAM_KIND_AC3, BE_PLUGIN_TAG_IGNBOUND, beCreateFrameParser<BeAc3FrameParser, BE_STREAM_KIND_AC3, BE_PLUGIN_TAG_IGNBOUND>);
	beParserRegister(BE_STREAM_KIND_DDP, BE_PLUGIN_TAG_IGNBOUND, beCreateFrameParser<BeEac3FrameParser, BE_STREAM_KIND_DDP, BE_PLUGIN_TAG_IGNBOUND>);
	beParserRegister(2, BE_PLUGIN_TAG_IGNBOUND, beCreateFrameParser<BeMpegVideoFrameParser, 2, BE_PLUGIN_TAG_IGNBOUND>);
	beParserRegister(4, BE_PLUGIN_TAG_MP4MDAT, beCreateVideoUnitParser<BeAvcUnitParser, 4>);
	beParserRegister(BE_STREAM_KIND_AAC, BE_PLUGIN_TAG_MP4MDAT, beCreateFrameParser<BeAacUnitParser, BE_STREAM_KIND_AAC, BE_PLUGIN_TAG_MP4MDAT>);
	beParserRegister(BE_STREAM_KIND_AC3, BE_PLUGIN_TAG_MP4MDAT, beCreateFrameParser<BeAc3UnitParser, BE_STREAM_KIND_AC3, BE_PLUGIN_TAG_MP4MDAT>);
	beParserRegister(BE_STREAM_KIND_DDP, BE_PLUGIN_TAG_MP4MDAT, beCreateFrameParser<BeEac3UnitParser, BE_STREAM_KIND_DDP, BE_PLUGIN_TAG_MP4MDAT>);
	beParserRegister(2, BE_PLUGIN_TAG_MP4MDAT, beCreateVideoUnitParser<BeMpegVideoUnitParser, 2>);

	if (!beLsInitialize())
		beLog(2, "[BECore] \x1b[31mInitLsStreamLib() failed!!\n\x1b[0m");
	beStreamRegister(reinterpret_cast<BeStreamCreator>(BeHttpStream::Create));
	beStreamRegister(reinterpret_cast<BeStreamCreator>(BePgdnMp4Stream::Create));
	beStreamRegister(BeTsIdxStream::Create);
	beStreamRegister(BeNullStream::Create);
	beStreamRegister(BeTsIdxAdapter::Create);
	beStreamRegister(beLsStreamCreate);

	beCcComponentRegister();
	beIstreamsrcRegister();
	beAumanRegister();
	beRingbufComponentRegister();
	beTsdecComponentRegister();
	beIsobmfdecComponentRegister();
	beAubufRegister();
	beAvcdecRegister();
	beAacdecRegister();
	beMp3decRegister();
	beVframebufRegister();
	beAframebufRegister();
	beAvsyncRegister();
	bePassThroughRegister();
	return true;
}

void bePlayerTerm()
{
	bePassThroughUnregister();
	beCcComponentUnregister();
	beIstreamsrcUnregister();
	beAumanUnregister();
	beRingbufComponentUnregister();
	beTsdecComponentUnregister();
	beIsobmfdecComponentUnregister();
	beAubufUnregister();
	beAvcdecUnregister();
	beAacdecUnregister();
	beMp3decUnregister();
	beVframebufUnregister();
	beAframebufUnregister();
	beAvsyncUnregister();

	beStreamUnregister(reinterpret_cast<BeStreamCreator>(BeHttpStream::Create));
	beStreamUnregister(reinterpret_cast<BeStreamCreator>(BePgdnMp4Stream::Create));
	beStreamUnregister(BeTsIdxStream::Create);
	beStreamUnregister(BeNullStream::Create);
	beStreamUnregister(BeTsIdxAdapter::Create);
	beStreamUnregister(beLsStreamCreate);
	beLsTerminate();

	beParserUnregister(2, BE_PLUGIN_TAG_MP4MDAT);
	beParserUnregister(BE_STREAM_KIND_DDP, BE_PLUGIN_TAG_MP4MDAT);
	beParserUnregister(BE_STREAM_KIND_AC3, BE_PLUGIN_TAG_MP4MDAT);
	beParserUnregister(BE_STREAM_KIND_AAC, BE_PLUGIN_TAG_MP4MDAT);
	beParserUnregister(4, BE_PLUGIN_TAG_MP4MDAT);
	beParserUnregister(2, BE_PLUGIN_TAG_IGNBOUND);
	beParserUnregister(BE_STREAM_KIND_DDP, BE_PLUGIN_TAG_IGNBOUND);
	beParserUnregister(BE_STREAM_KIND_AC3, BE_PLUGIN_TAG_IGNBOUND);
	beParserUnregister(BE_STREAM_KIND_MP3, BE_PLUGIN_TAG_IGNBOUND);
	beParserUnregister(BE_STREAM_KIND_M2BC, BE_PLUGIN_TAG_IGNBOUND);
	beParserUnregister(10005, BE_PLUGIN_TAG_IGNBOUND);
	beParserUnregister(BE_STREAM_KIND_AAC, BE_PLUGIN_TAG_IGNBOUND);
	beParserUnregister(4, BE_PLUGIN_TAG_IGNBOUND);
	beParserUnregister(2, BE_PLUGIN_TAG_USEBOUND);
	beParserUnregister(4, BE_PLUGIN_TAG_USEBOUND);
	beParserUnregister(BE_STREAM_KIND_CATEGORY_DEMUX, BE_PLUGIN_TAG_USEBOUND);
	beParserUnregister(BE_STREAM_KIND_CATEGORY_SOURCE, BE_PLUGIN_TAG_USEBOUND);

	BeComponentDescRegistry *descs = g_beComponentDescRegistry;
	if (descs) {
		descs->Unregister(BE_DESC_KIND_AVSTREAM);
		descs->Unregister(BE_DESC_KIND_AVSTREAM_END);
		descs->Unregister(BE_DESC_KIND_AU);
		descs->Unregister(BE_DESC_KIND_AU_PICTURE);
		descs->Unregister(BE_DESC_KIND_AU_AUDIO_FORMAT);
		descs->Unregister(BE_DESC_KIND_AU_MP3_FORMAT);
		descs->Unregister(BE_DESC_KIND_AU_AC3_FORMAT);
		descs->Unregister(BE_DESC_KIND_AU_EXT_FORMAT);
		descs->Unregister(BE_DESC_KIND_AU_SEQUENCE);
		descs->Unregister(BE_DESC_KIND_AU_FIRST);
		descs->Unregister(BE_DESC_KIND_VFRAME);
		descs->Unregister(BE_DESC_KIND_VFRAME_SIZE);
		descs->Unregister(BE_DESC_KIND_VFRAME_SIGNAL);
		descs->Unregister(BE_DESC_KIND_VFRAME_FIELDS);
		descs->Unregister(BE_DESC_KIND_AU_VIDEO_SIZE);
		descs->Unregister(BE_DESC_KIND_VFRAME_CROP);
		descs->Unregister(BE_DESC_KIND_VIDEO_METADATA);
		descs->Unregister(BE_DESC_KIND_AU_CODEC_CONFIG);
		descs->Unregister(BE_DESC_KIND_AFRAME);
		descs->Unregister(BE_DESC_KIND_AUDIO_METADATA);
		descs->Unregister(BE_DESC_KIND_OWNED_DATA);
		descs->Unregister(BE_DESC_KIND_VFRAME_REPEAT);
		descs->Unregister(BE_DESC_KIND_CC_DATA);
		beComponentDescRegistryDestroy();
	}

	BePluginRegistry *plugins = g_bePluginRegistry;
	if (plugins) {
		plugins->Unregister(BE_PLUGIN_STREAM_AVC, BE_PLUGIN_TAG_MP4MDAT);
		plugins->Unregister(BE_STREAM_KIND_CATEGORY_SOURCE, BE_PLUGIN_TAG_USEBOUND);
		plugins->Unregister(BE_STREAM_KIND_CATEGORY_DEMUX, BE_PLUGIN_TAG_USEBOUND);
		plugins->Unregister(BE_STREAM_KIND_CATEGORY_SOURCE, BE_PLUGIN_TAG_IGNBOUND);
		plugins->Unregister(BE_STREAM_KIND_CATEGORY_DEMUX, BE_PLUGIN_TAG_IGNBOUND);
		plugins->Unregister(BE_STREAM_KIND_CATEGORY_SOURCE, BE_PLUGIN_TAG_MP4MDAT);
		plugins->Unregister(BE_STREAM_KIND_CATEGORY_DEMUX, BE_PLUGIN_TAG_MP4MDAT);
		bePluginRegistryDestroy();
	}

	BeStreamKindTable *kinds = g_beStreamKindTable;
	if (kinds) {
		kinds->Unregister(4);
		kinds->Unregister(2);
		kinds->Unregister(BE_STREAM_KIND_AAC);
		kinds->Unregister(BE_STREAM_KIND_AC3);
		kinds->Unregister(10005);
		kinds->Unregister(BE_STREAM_KIND_M2BC);
		kinds->Unregister(BE_STREAM_KIND_MP3);
		kinds->Unregister(BE_STREAM_KIND_DDP);
		beStreamKindTableDestroy();
	}
	if (g_beAuTicketTable) {
		delete g_beAuTicketTable;
		g_beAuTicketTable = 0;
	}
	beStreamTerm();
	beComponentInfoRegistryDestroy();
	beStreamKindTableDestroy();
	beComponentDescRegistryDestroy();
	beParserRegistryDestroy();
	beComponentRegistryDestroy();
	beObjectManagerTerm();
}
