#include "avplayer_internal.h"

/* Base AvDecoder out-of-line virtual definitions (single vtable TU) */
AvDecoder::~AvDecoder()
{
}

int32_t AvDecoder::init(AvStreamDescriptor *desc)
{
	(void)desc;
	return -1;
}

int32_t AvDecoder::start()
{
	return -1;
}

int32_t AvDecoder::decode(AvAccessUnit *au, AvDecodedFrame *outFrame, int32_t playbackMode)
{
	(void)au;
	(void)outFrame;
	(void)playbackMode;
	return -1;
}

int32_t AvDecoder::flushFrames(AvDecodedFrame *outFrame, int32_t playbackMode)
{
	(void)outFrame;
	(void)playbackMode;
	return 0;
}

int32_t AvDecoder::shutdown()
{
	return -1;
}

int32_t AvDecoder::stop()
{
	return -1;
}

int32_t AvDecoder::flushOutput(AvDecodedFrame *outFrame)
{
	(void)outFrame;
	return -1;
}

/* AvAacDecoder implementation */
AvAacDecoder::AvAacDecoder()
{
	stopFlag = 0;
	contextMem = NULL;
	unmapUid = 0;
	vaContext = 0;
}

AvAacDecoder::~AvAacDecoder()
{
}

int32_t AvAacDecoder::init(AvStreamDescriptor *desc)
{
	if (desc->trackId != 2)
		return -1;

	sceClibMemset(&audioCtrl, 0, sizeof(audioCtrl));
	sceClibMemset(&aacInfo, 0, sizeof(aacInfo));
	sceClibMemcpy_safe(&descriptor, desc, sizeof(AvStreamDescriptor));

	avLogDebug(debugLevel, "Init", 55, " AAC Decoder Started ... ");

	aacInfo.aac.size = sizeof(SceAudiodecInfoAac);
	aacInfo.aac.isAdts = 0;
	aacInfo.aac.ch = desc->channelCount;
	audioCtrl.pInfo = &aacInfo;
	aacInfo.aac.samplingRate = desc->sampleRate;
	audioCtrl.size = sizeof(SceAudiodecCtrl);
	audioCtrl.wordLength = SCE_AUDIODEC_WORD_LENGTH_16BITS;

	avLogInfo(debugLevel, "Init", 65, "AAC Decoder initialized with: ");
	avLogInfo(debugLevel, "Init", 66, "\t\tNum of Channels:\t%d", aacInfo.aac.ch);
	avLogInfo(debugLevel, "Init", 67, "\t\tSampling Rate:\t%d", aacInfo.aac.samplingRate);
	avLogInfo(debugLevel, "Init", 68, "\t\tBits Per Sample: %d ", desc->samplesPerFrame);
	avLogInfo(debugLevel, "Init", 69, "\t\tavg bitrate: %d ", desc->audioObjectType);

	int32_t ctxSize = sceAudiodecGetContextSize(&audioCtrl, SCE_AUDIODEC_TYPE_AAC);
	if (ctxSize <= 0) {
		avLogError(debugLevel, "Init", 72, " Adec Get context size failed");
		return -1;
	}

	uint32_t allocSize = ((uint32_t)ctxSize + 0x1020FFu) & 0xFFF00000u;
	contextMem = memAlloc->allocateTexture(memAlloc->objectPointer, 0x100000u, allocSize);
	if (contextMem == NULL) {
		avLogError(debugLevel, "Init", 78, " Adec Cannot allocate req memory: %d ", allocSize);
		return -1;
	}

	unmapUid = sceCodecEngineOpenUnmapMemBlock(contextMem, allocSize);
	if (unmapUid < 0) {
		avLogError(debugLevel, "Init", 83,
		           " Adec Codec Engine cannot be Opened, 0x%x [%p 0x%x]",
		           unmapUid, contextMem, allocSize);
		return -1;
	}

	vaContext = sceCodecEngineAllocMemoryFromUnmapMemBlock(unmapUid, (SceSize)ctxSize, 0x100u);
	if (vaContext == 0) {
		avLogError(debugLevel, "Init", 88,
		           " Adec Codec Engine unmap allocation failed, 0x%x [0x%x %p 0x%x]",
		           0, unmapUid, contextMem, ctxSize);
		return -1;
	}

	int32_t ret = sceAudiodecCreateDecoderExternal(&audioCtrl, SCE_AUDIODEC_TYPE_AAC, vaContext, (SceUInt32)ctxSize);
	if (ret < 0) {
		avLogError(debugLevel, "Init", 93, " Adec cannot created Decoder, 0x%x", ret);
		return -1;
	}
	return 0;
}

int32_t AvAacDecoder::decode(AvAccessUnit *au, AvDecodedFrame *outFrame, int32_t playbackMode)
{
	(void)playbackMode;
	outFrame->pts = 0;
	if (stopFlag == 1)
		return 0;

	audioCtrl.pEs = au->buffer;
	audioCtrl.pPcm = outFrame->buffer;

	int32_t ret = sceAudiodecDecode(&audioCtrl);
	if (ret < 0) {
		avLogError(debugLevel, "DecodeFrame", 110, " Error (0x%x) Adec failed to decide frame", ret);
		return -1;
	}

	outFrame->heightOrSize = audioCtrl.outputPcmSize;
	outFrame->cropLeftOrReadOffset = 0;
	outFrame->pts = au->pts;
	outFrame->resetFlag = au->sampleFlags;
	return 1;
}

int32_t AvAacDecoder::shutdown()
{
	int32_t err = 0;
	avAtomicStore32(&stopFlag, 1u);

	SceUIntVAddr releasedVa;
	int32_t ret = sceAudiodecDeleteDecoderExternal(&audioCtrl, &releasedVa);
	if (ret < 0) {
		err = ret;
		avLogError(debugLevel, "Shutdown", 132, "Error Deleting Adec, 0x%x", ret);
	}

	if (unmapUid > 0) {
		if (vaContext != 0) {
			ret = sceCodecEngineFreeMemoryFromUnmapMemBlock(unmapUid, vaContext);
			if (ret < 0) {
				err = ret;
				avLogError(debugLevel, "Shutdown", 142,
				           "Cannot free unmap memory for Adec Codec Engine, 0x%x [0x%x %p]",
				           ret, unmapUid, (const void *)vaContext);
			}
		}
		ret = sceCodecEngineCloseUnmapMemBlock(unmapUid);
		if (ret < 0) {
			err = ret;
			avLogError(debugLevel, "Shutdown", 149,
			           "Cannot close Adec Codec Engine, 0x%x [0x%x %p]",
			           ret, unmapUid, (const void *)vaContext);
		}
	}

	if (contextMem != NULL)
		memAlloc->deallocateTexture(memAlloc->objectPointer, contextMem);

	avLogDebug(debugLevel, "Shutdown", 157, " AAC Decoder ShutDown ... ");
	return err;
}

/* AvAvcDecoder implementation */
AvAvcDecoder::AvAvcDecoder()
{
	codecMem = NULL;
	unmapUid = 0;
	vaVideodec = 0;
	vaAvcdec = 0;
	framePitch = 0;
	frameWidth = 0;
	frameHeight = 0;
	lastPts = 0;
	stopFlag = 0;
	pendingResetFlag = 0;
	suppliedCount = 0;
	decodedCount = 0;
	maxCapacity = 0;
	avcdecCtrl.handle = (uint32_t)-1;
}

AvAvcDecoder::~AvAvcDecoder()
{
}

int32_t AvAvcDecoder::init(AvStreamDescriptor *desc)
{
	avLogDebug(debugLevel, "Init", 63, " AVC Decoder Started ... ");

	sceClibMemset(&videodecCtrl, 0, sizeof(videodecCtrl));
	sceClibMemset(&avcdecCtrl, 0, sizeof(avcdecCtrl));
	avcdecCtrl.handle = (uint32_t)-1;

	SceVideodecQueryInitInfo initInfo;
	SceVideodecMemInfo memInfo;
	sceClibMemset(&initInfo, 0, sizeof(initInfo));
	sceClibMemset(&memInfo, 0, sizeof(memInfo));
	sceClibMemcpy_safe(&descriptor, desc, sizeof(AvStreamDescriptor));

	uint32_t alignedW = (desc->width + 15u) & ~15u;
	uint32_t alignedH = (desc->height + 15u) & ~15u;
	initInfo.hwAvc.size = sizeof(SceVideodecQueryInitInfoHwAvcdec);
	initInfo.hwAvc.horizontal = alignedW;
	initInfo.hwAvc.vertical = alignedH;
	initInfo.hwAvc.numOfStreams = 1;

	if (alignedW > 1920u || alignedH > 1080u) {
		avLogError(debugLevel, "Init", 82, " Resolution %d x %d not supported by AVC decoder ", alignedW, alignedH);
		return -1;
	}

	uint32_t calcMaxRef = 4608000u / (alignedW * alignedH);
	if (calcMaxRef > 16u)
		calcMaxRef = 16u;
	avLogInfo(debugLevel, "Init", 93, " Calculated max numof ref frames: %d ", calcMaxRef);

	if (desc->maxRefFrames > calcMaxRef)
		desc->maxRefFrames = (uint8_t)calcMaxRef;

	initInfo.hwAvc.numOfRefFrames = desc->maxRefFrames;
	framePitch = initInfo.hwAvc.horizontal;
	frameWidth = initInfo.hwAvc.horizontal;
	frameHeight = initInfo.hwAvc.vertical;

	avLogInfo(debugLevel, "Init", 110, "AVC Decoder initialized with: ");
	const char *profileName;
	if (desc->avcProfile == 66) {
		profileName = "Baseline Profile";
	} else if (desc->avcProfile == 77) {
		profileName = "Main Profile";
	} else if (desc->avcProfile == 88) {
		profileName = "Extended Profile";
	} else {
		profileName = "High profile";
	}
	avLogInfo(debugLevel, "Init", 111, "\t\tAVC Profile:\t\t%s ", profileName);
	avLogInfo(debugLevel, "Init", 112, "\t\tAVC Level:\t\t\t%1.2f ", (double)((float)desc->frameRateNum / 10.0f));
	avLogInfo(debugLevel, "Init", 113, "\t\tWidth: \t\t\t\t%d ", frameWidth);
	avLogInfo(debugLevel, "Init", 114, "\t\tHeight: \t\t\t%d ", frameHeight);
	avLogInfo(debugLevel, "Init", 115, "\t\tMax Ref Frames: \t%d ", initInfo.hwAvc.numOfRefFrames);
	avLogInfo(debugLevel, "Init", 116, "\t\tMax Decoding frames %d ", desc->maxDecFrames);

	int32_t ret = sceVideodecQueryMemSize(SCE_VIDEODEC_TYPE_HW_AVCDEC, &initInfo, &memInfo);
	if (ret < 0) {
		avLogError(debugLevel, "Init", 120, " Error retrieving Decoder Query, 0x%x ", ret);
		return ret;
	}

	SceAvcdecDecoderInfo decInfo;
	sceClibMemset(&decQuery, 0, sizeof(decQuery));
	sceClibMemset(&decInfo, 0, sizeof(decInfo));
	maxCapacity = calcMaxRef;
	decQuery.horizontal = initInfo.hwAvc.horizontal;
	decQuery.vertical = initInfo.hwAvc.vertical;
	decQuery.numOfRefFrames = initInfo.hwAvc.numOfRefFrames;

	ret = sceAvcdecQueryDecoderMemSize(SCE_VIDEODEC_TYPE_HW_AVCDEC, &decQuery, &decInfo);
	if (ret < 0) {
		avLogError(debugLevel, "Init", 137, " Error retrieving AVC Decoder Query, 0x%x", ret);
		return ret;
	}

	uint32_t totalMem = (decInfo.frameMemSize + memInfo.memSize + 0x101FFFu) & 0xFFF00000u;
	avLogInfo(debugLevel, "Init", 143,
	          "AVC Decoder created with Memory: %d {%d + %d} ",
	          totalMem, decInfo.frameMemSize, memInfo.memSize);

	codecMem = memAlloc->allocateTexture(memAlloc->objectPointer, 0x100000u, totalMem);
	if (codecMem == NULL) {
		avLogError(debugLevel, "Init", 146, "Vdec cannot allocate req memory: %d ", totalMem);
		return -1;
	}

	unmapUid = sceCodecEngineOpenUnmapMemBlock(codecMem, totalMem);
	if (unmapUid < 0) {
		avLogError(debugLevel, "Init", 151,
		           "Vdec Codec Engine cannot be Opened, 0x%x [%p 0x%x]",
		           unmapUid, codecMem, totalMem);
		return unmapUid;
	}

	vaVideodec = sceCodecEngineAllocMemoryFromUnmapMemBlock(unmapUid, memInfo.memSize, 0x40000u);
	if (vaVideodec == 0) {
		avLogError(debugLevel, "Init", 156,
		           "Vdec Codec Engine unmap allocation failed, 0x%x [0x%x %p 0x%x]",
		           0, unmapUid, codecMem, memInfo.memSize);
		return -1;
	}

	vaAvcdec = sceCodecEngineAllocMemoryFromUnmapMemBlock(unmapUid, decInfo.frameMemSize, 0x100000u);
	if (vaAvcdec == 0) {
		avLogError(debugLevel, "Init", 161,
		           "AVC Codec Engine unmap allocation failed, 0x%x [0x%x %p 0x%x]",
		           0, unmapUid, codecMem, decInfo.frameMemSize);
		return -1;
	}

	videodecCtrl.vaContext = vaVideodec;
	videodecCtrl.contextSize = memInfo.memSize;

	ret = sceVideodecInitLibraryWithUnmapMem(SCE_VIDEODEC_TYPE_HW_AVCDEC, &videodecCtrl, &initInfo);
	if (ret < 0) {
		avLogError(debugLevel, "Init", 172, "Error Initializing AVC library, 0x%x", ret);
		return -1;
	}

	avcdecCtrl.handle = 0;
	avcdecCtrl.frameBuf.pBuf = (void *)vaAvcdec;
	avcdecCtrl.frameBuf.size = decInfo.frameMemSize;

	ret = sceAvcdecCreateDecoder(SCE_VIDEODEC_TYPE_HW_AVCDEC, &avcdecCtrl, &decQuery);
	if (ret < 0) {
		avLogError(debugLevel, "Init", 183, "Error Creating AVC Decoder, 0x%x", ret);
	} else {
		int32_t avail = sceAvcdecDecodeAvailableSize(&avcdecCtrl);
		avLogDebug(debugLevel, "Init", 187, "Available size: %d ", avail);
	}
	return ret;
}

int32_t AvAvcDecoder::start()
{
	avAtomicStore32(&stopFlag, 0u);
	return 0;
}

int32_t AvAvcDecoder::decode(AvAccessUnit *au, AvDecodedFrame *outFrame, int32_t playbackMode)
{
	(void)playbackMode;
	if (stopFlag == 1)
		return 0;

	SceAvcdecAu avcAu;
	SceAvcdecPicture pic;
	SceAvcdecArrayPicture arrayPic;
	sceClibMemset(&avcAu, 0, sizeof(avcAu));
	sceClibMemset(&pic, 0, sizeof(pic));
	sceClibMemset(&arrayPic, 0, sizeof(arrayPic));

	if (au->sampleFlags != 0) {
		suppliedCount = 0;
		decodedCount = 0;
		avLogDebug(debugLevel, "DecodeFrame", 216, "Reset flag in Video frame %lld", (int64_t)au->pts);
		suppliedCount = 0;
		decodedCount = 0;
	}

	int64_t inPts;
	int64_t inDts;
	if (suppliedCount - decodedCount > maxCapacity) {
		inDts = -1LL;
		au->isConsumed = 0;
		inPts = -1LL;
	} else {
		if (au->pts != 0 || au->dts != 0) {
			inPts = (int64_t)au->pts;
			inDts = (int64_t)au->dts;
		} else {
			inDts = -1LL;
			inPts = -1LL;
		}
		avcAu.es.pBuf = au->buffer;
		avcAu.es.size = au->size;
		suppliedCount++;
	}

	avcAu.pts.upper = (uint32_t)((uint64_t)inPts >> 32);
	avcAu.pts.lower = (uint32_t)(inPts & 0xFFFFFFFFu);
	avcAu.dts.upper = (uint32_t)((uint64_t)inDts >> 32);
	avcAu.dts.lower = (uint32_t)(inDts & 0xFFFFFFFFu);

	pic.size = sizeof(SceAvcdecPicture);
	pic.frame.pixelType = SCE_AVCDEC_PIXEL_YUV420_PACKED_RASTER;
	pic.frame.framePitch = framePitch;
	pic.frame.frameWidth = frameWidth;
	pic.frame.frameHeight = frameHeight;
	pic.frame.pPicture[0] = outFrame->buffer;
	pic.frame.pPicture[1] = NULL;

	SceAvcdecPicture *picPtr = &pic;
	arrayPic.numOfOutput = 0;
	arrayPic.numOfElm = 1;
	arrayPic.pPicture = &picPtr;

	int32_t ret = sceAvcdecDecode(&avcdecCtrl, &avcAu, &arrayPic);
	if (ret < 0) {
		if (ret == SCE_AVCDEC_ERROR_ES_BUFFER_FULL) {
			avLogWarn(debugLevel, "DecodeFrame", 264, " AVC decoder busy, SCE_AVCDEC_ERROR_ES_BUFFER_FULL ");
			au->isConsumed = 0;
			suppliedCount--;
		} else if (ret == SCE_AVCDEC_ERROR_OUT_OF_MEMORY) {
			avLogWarn(debugLevel, "DecodeFrame", 268, "AVC decoder Out_of_memory ");
		} else if (ret == SCE_AVCDEC_ERROR_INVALID_STATE ||
		           ret == SCE_AVCDEC_ERROR_NOT_INITIALIZE ||
		           ret == SCE_AVCDEC_ERROR_INVALID_STREAM) {
			avLogError(debugLevel, "DecodeFrame", 273, " Error (0x%x) during Decode Frame. Stopped decoder ", ret);
			return ret;
		} else {
			avLogError(debugLevel, "DecodeFrame", 276, " Decoder Frame returned error: 0x%x ", ret);
			return ret;
		}
	}

	outFrame->width = pic.frame.frameWidth;
	outFrame->heightOrSize = pic.frame.frameHeight;
	outFrame->cropLeftOrReadOffset = pic.frame.frameCropLeftOffset;
	outFrame->cropRightOffset = pic.frame.frameCropRightOffset;
	outFrame->cropTopOffset = pic.frame.frameCropTopOffset;
	outFrame->cropBottomOffset = pic.frame.frameCropBottomOffset;

	int64_t outPts = (int64_t)(((uint64_t)pic.info.outputPts.upper << 32) + (uint64_t)pic.info.outputPts.lower);
	if (outPts < 0)
		outPts = 999;
	outFrame->pts = (uint64_t)outPts;

	if (arrayPic.numOfOutput != 0) {
		if (au->sampleFlags != 0) {
			outFrame->resetFlag = au->sampleFlags;
			avLogDebug(debugLevel, "DecodeFrame", 298,
			           " Frame decoded: input[%lld] output[%lld] ",
			           (int64_t)au->pts, outPts);
		} else {
			outFrame->resetFlag = pendingResetFlag;
			if (pendingResetFlag != 0) {
				avLogDebug(debugLevel, "DecodeFrame", 302,
				           " Frame decoded: input[%lld] output[%lld] ",
				           (int64_t)au->pts, outPts);
			}
		}
		pendingResetFlag = 0;
		decodedCount++;
	} else if (au->sampleFlags != 0) {
		pendingResetFlag = au->sampleFlags;
	}

	return (int32_t)arrayPic.numOfOutput;
}

int32_t AvAvcDecoder::flushFrames(AvDecodedFrame *outFrame, int32_t playbackMode)
{
	(void)playbackMode;
	SceAvcdecPicture pic;
	SceAvcdecArrayPicture arrayPic;
	sceClibMemset(&pic, 0, sizeof(pic));
	sceClibMemset(&arrayPic, 0, sizeof(arrayPic));

	pic.size = sizeof(SceAvcdecPicture);
	pic.frame.pixelType = SCE_AVCDEC_PIXEL_YUV420_PACKED_RASTER;
	pic.frame.framePitch = framePitch;
	pic.frame.frameWidth = frameWidth;
	pic.frame.frameHeight = frameHeight;
	pic.frame.pPicture[0] = outFrame->buffer;
	pic.frame.pPicture[1] = NULL;

	SceAvcdecPicture *picPtr = &pic;
	arrayPic.numOfOutput = 0;
	arrayPic.numOfElm = 1;
	arrayPic.pPicture = &picPtr;

	sceAvcdecDecodeStop(&avcdecCtrl, &arrayPic);

	outFrame->width = pic.frame.frameWidth;
	outFrame->heightOrSize = pic.frame.frameHeight;

	int64_t outPts = (int64_t)(((uint64_t)pic.info.outputPts.upper << 32) + (uint64_t)pic.info.outputPts.lower);
	if (outPts < 0)
		outPts = 999;

	if (arrayPic.numOfOutput != 0) {
		outFrame->resetFlag = pendingResetFlag;
		pendingResetFlag = 0;
	}
	outFrame->pts = (uint64_t)outPts;
	return (int32_t)arrayPic.numOfOutput;
}

int32_t AvAvcDecoder::stop()
{
	if (avcdecCtrl.handle != (uint32_t)-1) {
		int32_t ret = sceAvcdecDecodeFlush(&avcdecCtrl);
		if (ret < 0)
			avLogError(debugLevel, "Stop", 444, "Error Flush AVC library, 0x%x", ret);
		avAtomicStore32(&stopFlag, 1u);
	}
	return 0;
}

int32_t AvAvcDecoder::shutdown()
{
	stop();
	if (avcdecCtrl.handle == (uint32_t)-1)
		return 0;

	int32_t ret = sceAvcdecDeleteDecoder(&avcdecCtrl);
	if (ret < 0)
		avLogError(debugLevel, "Shutdown", 464, "Error Deleting AVC Decoder, 0x%x", ret);

	int32_t err = sceVideodecTermLibrary(SCE_VIDEODEC_TYPE_HW_AVCDEC);
	if (err < 0)
		avLogError(debugLevel, "Shutdown", 468, "Error Finalizing AVC library, 0x%x", err);

	if (unmapUid > 0) {
		if (vaAvcdec != 0) {
			ret = sceCodecEngineFreeMemoryFromUnmapMemBlock(unmapUid, vaAvcdec);
			if (ret < 0) {
				err = ret;
				avLogError(debugLevel, "Shutdown", 476,
				           "Cannot free unmap memory for AVC Codec Engine, 0x%x [0x%x %p]",
				           ret, unmapUid, (const void *)vaAvcdec);
			}
		}
		if (vaVideodec != 0) {
			ret = sceCodecEngineFreeMemoryFromUnmapMemBlock(unmapUid, vaVideodec);
			if (ret < 0) {
				err = ret;
				avLogError(debugLevel, "Shutdown", 485,
				           "Cannot free unmap memory for Video Codec Engine, 0x%x [0x%x %p]",
				           ret, unmapUid, (const void *)vaVideodec);
			}
		}
		ret = sceCodecEngineCloseUnmapMemBlock(unmapUid);
		if (ret < 0) {
			err = ret;
			avLogError(debugLevel, "Shutdown", 493,
			           "Cannot close Video Codec Engine, 0x%x [0x%x %p]",
			           ret, unmapUid, (const void *)vaVideodec);
		}
	}

	if (codecMem != NULL)
		memAlloc->deallocateTexture(memAlloc->objectPointer, codecMem);

	avLogDebug(debugLevel, "Shutdown", 501, " AVC Decoder ShutDown ... ");
	return err;
}

int32_t AvAvcDecoder::flushOutput(AvDecodedFrame *outFrame)
{
	if (outFrame == NULL)
		return -1;

	SceAvcdecAu avcAu;
	SceAvcdecPicture pic;
	SceAvcdecArrayPicture arrayPic;
	sceClibMemset(&avcAu, 0, sizeof(avcAu));
	sceClibMemset(&pic, 0, sizeof(pic));
	sceClibMemset(&arrayPic, 0, sizeof(arrayPic));

	uint32_t retries = 0;
	while (decodedCount < suppliedCount && retries < 50u) {
		avcAu.pts.upper = SCE_VIDEODEC_VOID_TIMESTAMP;
		avcAu.pts.lower = SCE_VIDEODEC_VOID_TIMESTAMP;
		avcAu.dts.upper = SCE_VIDEODEC_VOID_TIMESTAMP;
		avcAu.dts.lower = SCE_VIDEODEC_VOID_TIMESTAMP;

		pic.size = sizeof(SceAvcdecPicture);
		pic.frame.pixelType = SCE_AVCDEC_PIXEL_YUV420_PACKED_RASTER;
		pic.frame.framePitch = framePitch;
		pic.frame.frameWidth = frameWidth;
		pic.frame.frameHeight = frameHeight;
		pic.frame.pPicture[0] = outFrame->buffer;
		pic.frame.pPicture[1] = NULL;

		SceAvcdecPicture *picPtr = &pic;
		arrayPic.numOfOutput = 0;
		arrayPic.numOfElm = 1;
		arrayPic.pPicture = &picPtr;

		int32_t ret = sceAvcdecDecodeFlush(&avcdecCtrl);
		if (ret < 0) {
			avLogWarn(debugLevel, "Flush", 367, "Decoder error: 0x%x ", ret);
			return -1;
		}

		if (arrayPic.numOfOutput != 0)
			decodedCount++;
		else
			retries++;
	}

	avLogDebug(debugLevel, "Flush", 382,
	           "Supplied: %d, decoded %d, maxcapacity: %d ",
	           suppliedCount, decodedCount, maxCapacity);
	suppliedCount = 0;
	decodedCount = 0;
	return 0;
}
