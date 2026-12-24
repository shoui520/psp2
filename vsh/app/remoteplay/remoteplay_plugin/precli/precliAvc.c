/* AVC, with the hardware decoder. */
#include <std/string.h>
#include <avcdec.h>
#include <codecengine.h>
#include "precliDecoder.h"
#include "precli.h"

#define AVC_FRAME_MEMORY_ALIGN	0x100000

int precliAvcStart(void)
{
	return 0;
}

void precliAvcStop(void)
{
}

int precliAvcTerm(PrecliDecoder *decoder)
{
	if (decoder->initialized & PRECLI_DECODER_DECODER)
		sceAvcdecDeleteDecoder((SceAvcdecCtrl *)&decoder->ctrl);
	if (decoder->initialized & PRECLI_DECODER_FRAME_MEMORY)
		sceCodecEngineFreeMemoryFromUnmapMemBlock(g_precliCodecBlock, decoder->frameMemory);
	if (decoder->initialized & PRECLI_DECODER_LIBRARY)
		sceVideodecTermLibrary(SCE_VIDEODEC_TYPE_HW_AVCDEC);
	if (decoder->initialized & PRECLI_DECODER_LIBRARY_MEMORY)
		sceCodecEngineFreeMemoryFromUnmapMemBlock(g_precliCodecBlock,
							  decoder->libraryMemory);
	decoder->initialized = 0;
	return 0;
}

int precliAvcInit(PrecliDecoder *decoder, int codec, unsigned int width, unsigned int height,
		  int streams)
{
	SceVideodecQueryInitInfo initInfo;
	SceVideodecMemInfo memInfo;
	SceAvcdecQueryDecoderInfo decoderInfo;
	SceAvcdecDecoderInfo frameInfo;
	SceVideodecCtrl ctrl;
	int ret;

	width = (width + 15) & ~15;
	height = (height + 15) & ~15;
	decoder->pitch = width;
	decoder->width = width;
	decoder->height = height;
	precliAvTrace();

	do {
		sce_paf_memset(&initInfo, 0, sizeof(initInfo));
		initInfo.hwAvc.size = sizeof(initInfo.hwAvc);
		initInfo.hwAvc.horizontal = width;
		initInfo.hwAvc.vertical = height;
		initInfo.hwAvc.numOfRefFrames = 1;
		initInfo.hwAvc.numOfStreams = 1;
		ret = sceVideodecQueryMemSizeInternal(SCE_VIDEODEC_TYPE_HW_AVCDEC, &initInfo,
						      &memInfo);
		if (ret < 0)
			break;

		sce_paf_memset(&decoderInfo, 0, sizeof(decoderInfo));
		decoderInfo.horizontal = width;
		decoderInfo.vertical = height;
		decoderInfo.numOfRefFrames = 1;
		ret = sceAvcdecQueryDecoderMemSizeInternal(SCE_VIDEODEC_TYPE_HW_AVCDEC,
							   &decoderInfo, &frameInfo);
		if (ret < 0)
			break;

		ret = sceCodecEngineAllocMemoryFromUnmapMemBlock(
			g_precliCodecBlock, frameInfo.frameMemSize, AVC_FRAME_MEMORY_ALIGN);
		if (ret < 0)
			break;
		decoder->frameMemory = ret;
		decoder->initialized |= PRECLI_DECODER_FRAME_MEMORY;

		ret = sceCodecEngineAllocMemoryFromUnmapMemBlock(
			g_precliCodecBlock, memInfo.memSize, PRECLI_DECODER_MEMORY_ALIGN);
		if (ret < 0)
			break;
		decoder->libraryMemory = ret;
		decoder->initialized |= PRECLI_DECODER_LIBRARY_MEMORY;

		sce_paf_memset(&ctrl, 0, sizeof(ctrl));
		ctrl.vaContext = decoder->libraryMemory;
		ctrl.contextSize = memInfo.memSize;
		ret = sceVideodecInitLibraryWithUnmapMemInternal(SCE_VIDEODEC_TYPE_HW_AVCDEC, &ctrl,
								 &initInfo);
		if (ret < 0)
			break;
		decoder->initialized |= PRECLI_DECODER_LIBRARY;

		decoder->ctrl.handle = 0;
		decoder->ctrl.frameBuf = decoder->frameMemory;
		decoder->ctrl.frameSize = frameInfo.frameMemSize;
		ret = sceAvcdecCreateDecoderInternal(SCE_VIDEODEC_TYPE_HW_AVCDEC,
						     (SceAvcdecCtrl *)&decoder->ctrl, &decoderInfo);
		if (ret < 0)
			break;
		decoder->initialized |= PRECLI_DECODER_DECODER;
		precliAvTrace();
		return ret;
	} while (0);

	precliAvcTerm(decoder);
	return ret;
}

int precliAvcDecode(PrecliDecoder *decoder, uint32_t timestamp, void *in, int size, int *used,
		    void *out, char *finished)
{
	SceAvcdecPicture picture;
	SceAvcdecPicture *pictures = &picture;
	SceAvcdecArrayPicture array;
	SceAvcdecAu au;

	picture.size = sizeof(picture);
	picture.frame.pixelType = SCE_AVCDEC_PIXEL_YUV420_PACKED_RASTER;
	picture.frame.framePitch = decoder->pitch;
	picture.frame.frameWidth = decoder->width;
	picture.frame.frameHeight = decoder->height;
	picture.frame.pPicture[0] = out;
	picture.frame.pPicture[1] = NULL;
	array.numOfOutput = 0;
	array.numOfElm = 1;
	array.pPicture = &pictures;
	au.pts.upper = 0;
	au.pts.lower = timestamp;
	au.dts.upper = 0;
	au.dts.lower = timestamp;
	au.es.pBuf = in;
	au.es.size = size;

	int ret = sceAvcdecDecode((SceAvcdecCtrl *)&decoder->ctrl, &au, &array);
	if (ret == 0) {
		*used = size;
	} else if (ret == SCE_AVCDEC_ERROR_ES_BUFFER_FULL) {
		ret = 0;
		*used = 0;
	} else if (ret < 0) {
		return ret;
	}
	*finished = array.numOfOutput;
	return ret;
}

int precliAvcFlush(PrecliDecoder *decoder)
{
	return sceAvcdecDecodeFlush((SceAvcdecCtrl *)&decoder->ctrl);
}
