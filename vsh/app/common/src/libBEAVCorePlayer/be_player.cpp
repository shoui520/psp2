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

template BeObject *beCreateDesc<BeAvStreamPayloadDesc<BE_DESC_KIND_AVSTREAM>, BE_DESC_KIND_AVSTREAM>(int);
template BeObject *beCreateDesc<BeAvStreamPayloadDesc<BE_DESC_KIND_AVSTREAM_END>, BE_DESC_KIND_AVSTREAM_END>(int);
template BeObject *beCreateDesc<BeAuDesc, BE_DESC_KIND_AU>(int);
template BeObject *beCreateDesc<BeAuPictureDesc, BE_DESC_KIND_AU_PICTURE>(int);
template BeObject *beCreateDesc<BeAuAudioFormatDesc, BE_DESC_KIND_AU_AUDIO_FORMAT>(int);
template BeObject *beCreateDesc<BeAuMp3FormatDesc, BE_DESC_KIND_AU_MP3_FORMAT>(int);
template BeObject *beCreateDesc<BeAuAc3FormatDesc, BE_DESC_KIND_AU_AC3_FORMAT>(int);
template BeObject *beCreateDesc<BeAuExtFormatDesc, BE_DESC_KIND_AU_EXT_FORMAT>(int);
template BeObject *beCreateDesc<BeAuSequenceDesc, BE_DESC_KIND_AU_SEQUENCE>(int);
template BeObject *beCreateDesc<BeAuFirstDesc, BE_DESC_KIND_AU_FIRST>(int);
template BeObject *beCreateDesc<BeVideoFrameDesc, BE_DESC_KIND_VFRAME>(int);
template BeObject *beCreateDesc<BeVframeSizeDesc, BE_DESC_KIND_VFRAME_SIZE>(int);
template BeObject *beCreateDesc<BeVideoSignalDesc, BE_DESC_KIND_VFRAME_SIGNAL>(int);
template BeObject *beCreateDesc<BeVideoFieldsDesc, BE_DESC_KIND_VFRAME_FIELDS>(int);
template BeObject *beCreateDesc<BeAuVideoSizeDesc, BE_DESC_KIND_AU_VIDEO_SIZE>(int);
template BeObject *beCreateDesc<BeVideoCropDesc, BE_DESC_KIND_VFRAME_CROP>(int);
template BeObject *beCreateDesc<BeVideoMetadataDesc, BE_DESC_KIND_VIDEO_METADATA>(int);
template BeObject *beCreateDesc<BeAuCodecConfigDesc, BE_DESC_KIND_AU_CODEC_CONFIG>(int);
template BeObject *beCreateDesc<BeAudioFrameDesc, BE_DESC_KIND_AFRAME>(int);
template BeObject *beCreateDesc<BeAudioMetadataDesc, BE_DESC_KIND_AUDIO_METADATA>(int);
template BeObject *beCreateDesc<BeOwnedDesc, BE_DESC_KIND_OWNED_DATA>(int);
template BeObject *beCreateDesc<BeVframeRepeatDesc, BE_DESC_KIND_VFRAME_REPEAT>(int);
template BeObject *beCreateDesc<BeCcDataRefDesc, BE_DESC_KIND_CC_DATA>(int);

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
