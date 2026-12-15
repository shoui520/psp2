#include "AvcDecoderVita.h"

#include <codecengine.h>
#include <kernel/sysmem.h>
#include <sstream>
#include <string.h>
#include <videodec.h>

extern "C" {
extern bool nongameApp;

int sceVideodecSetConfig(SceUInt32 codecType, SceUInt32 config);
int sceAvcdecSetLowDelayModeNongameapp(SceUInt32 codecType, SceUInt32 mode);
int sceAvcdecQueryDecoderMemSizeNongameapp(SceUInt32 codecType, const SceAvcdecQueryDecoderInfo *pQuery, SceAvcdecDecoderInfo *pDecoderInfo);
int sceVideodecQueryMemSizeNongameapp(SceUInt32 codecType, const SceVideodecQueryInitInfoHwAvcdec *pInitInfo, SceUInt32 *pMemSize);
int sceVideodecInitLibraryWithUnmapMemNongameapp(SceUInt32 codecType, const void *pUnmapMemInfo, const SceVideodecQueryInitInfoHwAvcdec *pInitInfo);
int sceVideodecInitLibraryNongameapp(SceUInt32 codecType, const SceVideodecQueryInitInfoHwAvcdec *pInitInfo);
int sceAvcdecCreateDecoderNongameapp(SceUInt32 codecType, SceAvcdecCtrl *pCtrl, const SceAvcdecQueryDecoderInfo *pQuery);
int sceAvcdecDecodeAuNongameapp(SceAvcdecCtrl *pCtrl, const SceAvcdecAu *pAu, const int *pUserdata);
int sceAvcdecDecodeGetPictureNongameapp(SceAvcdecCtrl *pCtrl, SceAvcdecArrayPicture *pArrayPicture, const int *pUserdata);
}

struct VideodecUnmapMemInfo {
	SceUInt32 reserved[3];
	SceUInt32 addr;
	SceUInt32 size;
};

class AvcMemBlockAllocator {
public:
	AvcMemBlockAllocator(const char *name)
		: m_name(name)
		, m_memBlockId(-1)
		, m_align(0x100000)
		, m_memType((SceKernelMemBlockType)0x09408060U)
		, m_reqSize(0)
		, m_allocSize(0)
	{
	}

	virtual ~AvcMemBlockAllocator()
	{
		free();
	}

	virtual void *alloc(SceUInt32 size)
	{
		m_reqSize = size;
		m_allocSize = (m_reqSize + m_align - 1) & ~(m_align - 1);
		SceKernelAllocMemBlockOpt opt;
		memset(&opt, 0, sizeof(opt));
		opt.size = sizeof(opt);
		initOpt(&opt);
		m_memBlockId = sceKernelAllocMemBlock(m_name, m_memType, m_allocSize, &opt);
		if (m_memBlockId < 0)
			return 0;
		void *base = 0;
		if (sceKernelGetMemBlockBase(m_memBlockId, &base) < 0)
			return 0;
		return base;
	}

	virtual void free()
	{
		if (m_memBlockId != -1) {
			sceKernelFreeMemBlock(m_memBlockId);
			m_memBlockId = -1;
		}
	}

	virtual void initOpt(SceKernelAllocMemBlockOpt *opt)
	{
		opt->attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_ALIGNMENT;
		opt->alignment = m_align;
	}

	SceUInt32 getReqSize() const { return m_reqSize; }

protected:
	const char *m_name;
	SceUID m_memBlockId;
	SceUInt32 m_align;
	SceKernelMemBlockType m_memType;
	SceUInt32 m_reqSize;
	SceUInt32 m_allocSize;
};

class AvcUnmapMemBlockAllocator : public AvcMemBlockAllocator {
public:
	AvcUnmapMemBlockAllocator(const char *name)
		: AvcMemBlockAllocator(name)
		, m_codecEngineUid(-1)
	{
		m_align = 0x100000;
		m_memType = (SceKernelMemBlockType)0x0D808060U;
	}

	virtual ~AvcUnmapMemBlockAllocator()
	{
		free();
	}

	virtual void *alloc(SceUInt32 size)
	{
		void *base = AvcMemBlockAllocator::alloc(size);
		if (!base)
			return 0;
		m_codecEngineUid = sceCodecEngineOpenUnmapMemBlock(base, m_allocSize);
		if (m_codecEngineUid < 0)
			return 0;
		m_vaddr = sceCodecEngineAllocMemoryFromUnmapMemBlock(m_codecEngineUid, m_reqSize, m_align);
		if (!m_vaddr)
			return 0;
		return (void *)m_vaddr;
	}

	virtual void free()
	{
		if (m_codecEngineUid != -1) {
			if (m_vaddr != 0) {
				sceCodecEngineFreeMemoryFromUnmapMemBlock(m_codecEngineUid, m_vaddr);
				m_vaddr = 0;
			}
			sceCodecEngineCloseUnmapMemBlock(m_codecEngineUid);
			m_codecEngineUid = -1;
		}
		AvcMemBlockAllocator::free();
	}

	virtual void initOpt(SceKernelAllocMemBlockOpt *opt)
	{
		(void)opt;
	}

private:
	SceUID m_codecEngineUid;
	SceUInt32 m_vaddr;
};

static AvcMemBlockAllocator *s_avcdecMem = 0;
static AvcMemBlockAllocator *s_videodecMem = 0;
static SceUInt32 s_alignedWidth = 0;
static SceUInt32 s_alignedHeight = 0;
static SceAvcdecCtrl s_avcdecCtrl;

int avcdecInit(int width, int height, int frameBufCount)
{
	SceUInt32 alignedW = (SceUInt32)((width + 15) & ~15);
	SceUInt32 alignedH = (SceUInt32)((height + 15) & ~15);
	s_alignedWidth = alignedW;
	s_alignedHeight = alignedH;

	if (nongameApp) {
		s_avcdecMem = new AvcUnmapMemBlockAllocator("ScePs4LinkAvcdec");
		s_videodecMem = new AvcUnmapMemBlockAllocator("ScePs4LinkVideodec");
	} else {
		s_avcdecMem = new AvcMemBlockAllocator("ScePs4LinkAvcdec");
	}

	if (sceVideodecSetConfig(SCE_VIDEODEC_TYPE_HW_AVCDEC, 2) < 0)
		return -1;
	if (sceAvcdecSetLowDelayModeNongameapp(SCE_VIDEODEC_TYPE_HW_AVCDEC, 6) < 0)
		return -1;

	SceAvcdecQueryDecoderInfo queryInfo;
	memset(&queryInfo, 0, sizeof(queryInfo));
	queryInfo.horizontal = alignedW;
	queryInfo.vertical = alignedH;
	queryInfo.numOfRefFrames = (SceUInt32)frameBufCount;

	SceAvcdecDecoderInfo decInfo;
	int ret = sceAvcdecQueryDecoderMemSizeNongameapp(SCE_VIDEODEC_TYPE_HW_AVCDEC, &queryInfo, &decInfo);
	if (ret < 0) {
		avcdecLogError("sceAvcdecQueryDecoderMemSize", ret);
		return -1;
	}

	void *avcMem = s_avcdecMem->alloc(decInfo.frameMemSize);
	if (!avcMem)
		return -1;

	SceVideodecQueryInitInfoHwAvcdec initInfo;
	memset(&initInfo, 0, sizeof(initInfo));
	initInfo.size = sizeof(initInfo);
	initInfo.horizontal = alignedW;
	initInfo.vertical = alignedH;
	initInfo.numOfRefFrames = (SceUInt32)frameBufCount;
	initInfo.numOfStreams = 1;

	if (nongameApp) {
		SceUInt32 videodecMemSize = 0;
		ret = sceVideodecQueryMemSizeNongameapp(SCE_VIDEODEC_TYPE_HW_AVCDEC, &initInfo, &videodecMemSize);
		if (ret < 0) {
			videodecLogError("sceVideodecInitLibrary", ret);
			return -1;
		}
		void *vdecMem = s_videodecMem->alloc(videodecMemSize);
		if (!vdecMem)
			return -1;
		VideodecUnmapMemInfo unmapInfo;
		memset(&unmapInfo, 0, sizeof(unmapInfo));
		unmapInfo.addr = (SceUInt32)vdecMem;
		unmapInfo.size = s_videodecMem->getReqSize();
		if (sceVideodecInitLibraryWithUnmapMemNongameapp(SCE_VIDEODEC_TYPE_HW_AVCDEC, &unmapInfo, &initInfo) < 0)
			return -1;
	} else {
		if (sceVideodecInitLibraryNongameapp(SCE_VIDEODEC_TYPE_HW_AVCDEC, &initInfo) < 0)
			return -1;
	}

	memset(&s_avcdecCtrl, 0, sizeof(s_avcdecCtrl));
	s_avcdecCtrl.handle = 0;
	s_avcdecCtrl.frameBuf.pBuf = avcMem;
	s_avcdecCtrl.frameBuf.size = decInfo.frameMemSize;

	ret = sceAvcdecCreateDecoderNongameapp(SCE_VIDEODEC_TYPE_HW_AVCDEC, &s_avcdecCtrl, &queryInfo);
	if (ret < 0) {
		avcdecLogError("sceAvcdecCreateDecoder", ret);
	}
	return ret;
}

int avcdecTerm()
{
	int ret = sceAvcdecDeleteDecoder(&s_avcdecCtrl);
	if (ret < 0) {
		avcdecLogError("sceAvcdecDeleteDecoder", ret);
	}
	ret = sceVideodecTermLibrary(SCE_VIDEODEC_TYPE_HW_AVCDEC);
	if (ret < 0) {
		videodecLogError("sceVideodecTermLibrary", ret);
	}
	if (s_avcdecMem) {
		s_avcdecMem->free();
		delete s_avcdecMem;
		s_avcdecMem = 0;
	}
	if (s_videodecMem) {
		s_videodecMem->free();
		delete s_videodecMem;
		s_videodecMem = 0;
	}
	return ret;
}

int avcdecSetupPicture(AvcDecodeFrame *frame)
{
	frame->picture.size = sizeof(SceAvcdecPicture);
	frame->picture.frame.pixelType = SCE_AVCDEC_PIXEL_RGBA8888;
	frame->picture.frame.framePitch = s_alignedWidth;
	frame->picture.frame.frameWidth = s_alignedWidth;
	frame->picture.frame.frameHeight = s_alignedHeight;
	frame->pPicturePtr = &frame->picture;
	frame->arrayPicture.numOfOutput = 0;
	frame->arrayPicture.numOfElm = 1;
	frame->arrayPicture.pPicture = &frame->pPicturePtr;
	frame->picture.frame.pPicture[0] = frame->pBuffer;
	frame->picture.frame.pPicture[1] = 0;
	return 0;
}

int avcdecDecodeAu(void *esData, SceUInt32 esSize, int userdata)
{
	int ud = userdata;
	SceAvcdecAu au;
	au.pts.upper = 0xFFFFFFFFU;
	au.pts.lower = 0xFFFFFFFFU;
	au.dts.upper = 0xFFFFFFFFU;
	au.dts.lower = 0xFFFFFFFFU;
	au.es.pBuf = esData;
	au.es.size = esSize;
	return sceAvcdecDecodeAuNongameapp(&s_avcdecCtrl, &au, &ud);
}

int avcdecDecodeGetPicture(AvcDecodeFrame *frame, int userdata)
{
	int ud = userdata;
	sceAvcdecDecodeGetPictureNongameapp(&s_avcdecCtrl, &frame->arrayPicture, &ud);
	return (int)frame->arrayPicture.numOfOutput;
}

void avcdecLogError(const char *funcName, SceInt32 err)
{
	std::stringstream ss;
	ss << funcName << " -";
	switch (err) {
	case (SceInt32)0x80620002U:
		ss << "SCE_AVCDEC_ERROR_INVALID_PARAM: Specified parameter is not appropriate";
		break;
	case (SceInt32)0x80620003U:
		ss << "SCE_AVCDEC_ERROR_OUT_OF_MEMORY: Not enough memory";
		break;
	case (SceInt32)0x80620004U:
		ss << "SCE_AVCDEC_ERROR_INVALID_STATE: A function was called from an inappropriate state";
		break;
	case (SceInt32)0x80620005U:
		ss << "SCE_AVCDEC_ERROR_UNSUPPORT_IMAGE_SIZE: Image size is not supported";
		break;
	case (SceInt32)0x80620006U:
		ss << "SCE_AVCDEC_ERROR_INVALID_COLOR_FORMAT: Color space format is not supported by color space conversion function";
		break;
	case (SceInt32)0x80620007U:
		ss << "SCE_AVCDEC_ERROR_NOT_PHY_CONTINUOUS_MEMORY: Physical address of specified memory area is not continuous";
		break;
	case (SceInt32)0x80620008U:
		ss << "SCE_AVCDEC_ERROR_ALREADY_USED: Already initialized";
		break;
	case (SceInt32)0x80620009U:
		ss << "SCE_AVCDEC_ERROR_INVALID_POINTER: Invalid pointer argument";
		break;
	case (SceInt32)0x8062000AU:
		ss << "SCE_AVCDEC_ERROR_ES_BUFFER_FULL: Unable to input ES to AVC decoder";
		break;
	case (SceInt32)0x8062000BU:
		ss << "SCE_AVCDEC_ERROR_INITIALIZE: Unable to initialize";
		break;
	case (SceInt32)0x8062000CU:
		ss << "SCE_AVCDEC_ERROR_NOT_INITIALIZE: Not initialized";
		break;
	case (SceInt32)0x8062000DU:
		ss << "SCE_AVCDEC_ERROR_INVALID_STREAM: Error in stream during decoding";
		break;
	case (SceInt32)0x8062000EU:
		ss << "SCE_AVCDEC_ERROR_INVALID_ARGUMENT_SIZE: Value of sizeof (structure) is not specified in size member of structure";
		break;
	case (SceInt32)0x8062000FU:
		ss << "SCE_AVCDEC_ERROR_GREATER_THAN_1200_AT_LV30: Input ES is Lv 3.0 or lower and the number of horizontal pixels exceed 1200";
		break;
	default:
		ss << "UNKNOWN SCE_AVCDEC_ERROR";
		break;
	}
	ss.str();
}

void videodecLogError(const char *funcName, SceInt32 err)
{
	std::stringstream ss;
	ss << funcName << " -";
	switch (err) {
	case (SceInt32)0x80620802U:
		ss << "SCE_VIDEODEC_ERROR_INVALID_PARAM: Specified parameter is not appropriate";
		break;
	case (SceInt32)0x80620803U:
		ss << "SCE_VIDEODEC_ERROR_OUT_OF_MEMORY: Not enough memory";
		break;
	case (SceInt32)0x80620804U:
		ss << "SCE_VIDEODEC_ERROR_INVALID_STATE: A function was called from an inappropriate state";
		break;
	case (SceInt32)0x80620805U:
		ss << "SCE_VIDEODEC_ERROR_UNSUPPORT_IMAGE_SIZE: Image size is not supported";
		break;
	case (SceInt32)0x80620806U:
		ss << "SCE_VIDEODEC_ERROR_INVALID_COLOR_FORMAT: Color space format is not supported by color space conversion function";
		break;
	case (SceInt32)0x80620807U:
		ss << "SCE_VIDEODEC_ERROR_NOT_PHY_CONTINUOUS_MEMORY: Physical address of specified memory area is not continuous";
		break;
	case (SceInt32)0x80620808U:
		ss << "SCE_VIDEODEC_ERROR_ALREADY_USED: Already initialized";
		break;
	case (SceInt32)0x80620809U:
		ss << "SCE_VIDEODEC_ERROR_INVALID_POINTER: Invalid pointer argument";
		break;
	case (SceInt32)0x8062080AU:
		ss << "SCE_VIDEODEC_ERROR_ES_BUFFER_FULL: Unable to input ES to video decoder";
		break;
	case (SceInt32)0x8062080BU:
		ss << "SCE_VIDEODEC_ERROR_INITIALIZE: Unable to initialize";
		break;
	case (SceInt32)0x8062080CU:
		ss << "SCE_VIDEODEC_ERROR_NOT_INITIALIZE: Not initialized";
		break;
	case (SceInt32)0x8062080DU:
		ss << "SCE_VIDEODEC_ERROR_INVALID_STREAM: Error in stream during decoding";
		break;
	case (SceInt32)0x8062080EU:
		ss << "SCE_VIDEODEC_ERROR_INVALID_ARGUMENT_SIZE: Value of sizeof (structure) is not specified in size member of structure";
		break;
	default:
		ss << "UNKNOWN SCE_VIDEODEC_ERROR";
		break;
	}
	ss.str();
}
