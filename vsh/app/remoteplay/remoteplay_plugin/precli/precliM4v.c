/* MPEG-4 video, with the hardware decoder. */
#include <std/string.h>
#include <avcdec.h>
#include <codecengine.h>
#include "precliDecoder.h"
#include "precli.h"

#define M4V_STREAM_MAX	0x38000

int precliM4vStart(void)
{
	return 0;
}

void precliM4vStop(void)
{
}

int precliM4vTerm(PrecliDecoder *decoder)
{
	if (decoder->initialized & PRECLI_DECODER_DECODER)
		sceM4vdecDeleteDecoder((SceAvcdecCtrl *)&decoder->ctrl);
	if (decoder->initialized & PRECLI_DECODER_FRAME_MEMORY)
		sceCodecEngineFreeMemoryFromUnmapMemBlock(g_precliCodecBlock, decoder->frameMemory);
	if (decoder->initialized & PRECLI_DECODER_LIBRARY)
		sceVideodecTermLibrary(VIDEODEC_TYPE_HW_M4VDEC);
	if (decoder->initialized & PRECLI_DECODER_LIBRARY_MEMORY)
		sceCodecEngineFreeMemoryFromUnmapMemBlock(g_precliCodecBlock,
							  decoder->libraryMemory);
	decoder->initialized = 0;
	return 0;
}

int precliM4vInit(PrecliDecoder *decoder, unsigned int width, unsigned int height,
		  int streams)
{
	SceVideodecQueryInitInfo initInfo;
	SceVideodecMemInfo memInfo;
	M4vdecQueryDecoderInfo decoderInfo;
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
		ret = sceVideodecQueryMemSizeInternal(VIDEODEC_TYPE_HW_M4VDEC, &initInfo,
						      &memInfo);
		if (ret < 0)
			break;

		sce_paf_memset(&decoderInfo, 0, sizeof(decoderInfo));
		decoderInfo.horizontal = width;
		decoderInfo.vertical = height;
		decoderInfo.maxStreamSize = M4V_STREAM_MAX;
		ret = sceM4vdecQueryDecoderMemSize(VIDEODEC_TYPE_HW_M4VDEC, &decoderInfo,
						   &frameInfo);
		if (ret < 0)
			break;

		ret = sceCodecEngineAllocMemoryFromUnmapMemBlock(
			g_precliCodecBlock, frameInfo.frameMemSize, PRECLI_DECODER_MEMORY_ALIGN);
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
		ret = sceVideodecInitLibraryWithUnmapMemInternal(VIDEODEC_TYPE_HW_M4VDEC, &ctrl,
								 &initInfo);
		if (ret < 0)
			break;
		decoder->initialized |= PRECLI_DECODER_LIBRARY;

		decoder->ctrl.handle = 0;
		decoder->ctrl.frameBuf = decoder->frameMemory;
		decoder->ctrl.frameSize = frameInfo.frameMemSize;
		ret = sceM4vdecCreateDecoderInternal(VIDEODEC_TYPE_HW_M4VDEC,
						     (SceAvcdecCtrl *)&decoder->ctrl, &decoderInfo);
		if (ret < 0)
			break;
		decoder->initialized |= PRECLI_DECODER_DECODER;
		precliAvTrace();
		return ret;
	} while (0);

	precliM4vTerm(decoder);
	return ret;
}

int precliM4vDecode(PrecliDecoder *decoder, uint32_t timestamp, void *in, int size, int *used,
		    void *out, char *finished)
{
	M4vdecPicture picture;
	M4vdecPicture *pictures = &picture;
	M4vdecArrayPicture array;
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

	int ret = sceM4vdecDecode((SceAvcdecCtrl *)&decoder->ctrl, &au, &array);
	if (ret == 0)
		*used = size;
	else if (ret == M4VDEC_ERROR_ES_BUFFER_FULL)
		*used = 0;
	else if (ret < 0)
		return ret;

	/* the picture comes out with the next call */
	sce_paf_memset(&au, 0, sizeof(au));
	ret = sceM4vdecDecode((SceAvcdecCtrl *)&decoder->ctrl, &au, &array);
	if (ret == 0) {
		*used = size;
	} else if (ret == M4VDEC_ERROR_ES_BUFFER_FULL) {
		ret = 0;
		*used = 0;
	} else if (ret < 0) {
		return ret;
	}
	*finished = array.numOfOutput;
	return ret;
}

int precliM4vFlush(PrecliDecoder *decoder)
{
	return sceM4vdecDecodeFlush((SceAvcdecCtrl *)&decoder->ctrl);
}
