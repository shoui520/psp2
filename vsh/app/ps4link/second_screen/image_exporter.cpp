#include "second_screen.h"
#include <std/string.h>
#include <file/localfile.h>
extern "C" {
#include <scejpeg.h>
#include <scejpegenc.h>

int sceJpegEncoderGetContextSize(void);
int sceJpegEncoderInitWithParam(SceJpegEncoderContext context,
				const SceJpegEncoderInitParam *pInitParam);
int sceJpegEncoderEncode(SceJpegEncoderContext context, const void *pYCbCr);
int sceJpegEncoderEnd(SceJpegEncoderContext context);
int sceJpegEncoderSetValidRegion(SceJpegEncoderContext context, int iFrameWidth, int iFrameHeight);
int sceJpegEncoderSetCompressionRatio(SceJpegEncoderContext context, int iRatio);
int sceJpegEncoderSetHeaderMode(SceJpegEncoderContext context, int iMode);
int sceJpegEncoderCsc(SceJpegEncoderContext context, void *pYCbCr, const void *pRGBA,
		      int iFrameWidth, int inputPixelFormat);
int sceAppUtilPhotoMount(void);
int sceAppUtilPhotoUmount(void);
int32_t scePngDec(void *dst, uint32_t dstSize, const void *src, uint32_t srcSize,
		  int32_t *outWidth, int32_t *outHeight, int32_t *outFormat);
int32_t scePngConvertToRGBA(void *dst, const void *src, int32_t width, int32_t height,
			    int32_t format);
int32_t scePngEnc(void *pOut, const void *pIn, uint32_t width, uint32_t height,
		  uint32_t stride, int32_t pixelFormat);
}

using paf::string;
using paf::ui::WebView;
using paf::job::JobItem;
using paf::common::SharedPtr;
using paf::thread::RMutex;

struct ScaleContext {
	uint32_t scale;
	uint32_t orientation;
	uint32_t maxX;
	uint32_t maxY;
};

static inline int CheckJobCanceled(JobItem *job)
{
	if (job->IsCanceled())
		return 1;
	RMutex::main_thread_mutex.Lock();
	if (IsWaitDialogCanceled()) {
		RMutex::main_thread_mutex.Unlock();
		return 2;
	}
	RMutex::main_thread_mutex.Unlock();
	return 0;
}

__attribute__((noinline)) static uint32_t AveragePixelBlock(const uint8_t *src, uint32_t strideBytes,
				  uint32_t srcW, uint32_t srcH,
				  const ScaleContext *ctx, uint32_t dstX, uint32_t dstY)
{
	uint32_t scale = ctx->scale;
	uint32_t ox = dstX;
	uint32_t oy;

	switch (ctx->orientation) {
	case 2:
		ox = ctx->maxX - dstX;
		oy = dstY;
		break;
	case 3:
		ox = ctx->maxX - dstX;
		oy = ctx->maxY - dstY;
		break;
	case 4:
		oy = ctx->maxY - dstY;
		break;
	case 5:
		ox = dstY;
		oy = dstX;
		break;
	case 6:
		ox = dstY;
		oy = ctx->maxX - dstX;
		break;
	case 7:
		ox = ctx->maxY - dstY;
		oy = ctx->maxX - dstX;
		break;
	case 8:
		ox = ctx->maxY - dstY;
		oy = dstX;
		break;
	default:
		oy = dstY;
		break;
	}

	uint32_t baseX = ox * scale;
	uint32_t baseY = oy * scale;
	uint32_t sumR = 0;
	uint32_t sumG = 0;
	uint32_t sumB = 0;
	uint32_t sumA = 0;

	if (scale != 0) {
		const uint8_t *rowBase = src + strideBytes * baseY;
		uint32_t sy = baseY;
		for (uint32_t dy = 0; dy < scale && sy < srcH; dy++, sy++) {
			uint32_t sx = baseX;
			for (uint32_t dx = 0; dx < scale && sx < srcW; dx++, sx++) {
				uint32_t px = reinterpret_cast<const uint32_t *>(rowBase)[baseX];
				sumR += (px & 0xFFU);
				sumG += ((px >> 8) & 0xFFU);
				sumB += ((px >> 16) & 0xFFU);
				sumA += (px >> 24);
			}
		}
	}

	uint32_t denom = scale * scale;
	return (sumR / denom) | ((sumG / denom) << 8) | ((sumB / denom) << 16) | ((sumA / denom) << 24);
}

static int DecodeJpeg(WebBridgeMemBlock *ycbcrBuf, WebBridgeMemBlock *rgbaBuf,
		      SceSize jpegSize, uint32_t scale,
		      uint32_t *outWidth, uint32_t *outHeight)
{
	*outWidth = 0;
	*outHeight = 0;

	int downscaleFlag;
	switch (scale) {
	case 8:
		downscaleFlag = 64;
		break;
	case 4:
		downscaleFlag = 32;
		break;
	case 2:
		downscaleFlag = 16;
		break;
	default:
		downscaleFlag = 0;
		break;
	}

	SceJpegMJpegInitParam initParam;
	initParam.size = sizeof(initParam);
	initParam.maxSplitDecoder = 0;
	initParam.option = 1;
	int ret = sceJpegInitMJpegWithParam(&initParam);
	if (ret < 0)
		return ret;

	SceJpegOutputInfo output;
	int decodeMode = downscaleFlag + 2;
	ret = sceJpegGetOutputInfo(static_cast<const unsigned char *>(rgbaBuf->m_base),
				   jpegSize, -1, decodeMode, &output);
	if (ret < 0) {
		sceJpegFinishMJpeg();
		return ret;
	}

	int sampling = 0;
	if ((output.colorSpace & 0xFFFF0000) == 0x20000) {
		uint16_t cs = (uint16_t)output.colorSpace;
		switch (cs) {
		case 0x202:
			sampling = 4;
			decodeMode = downscaleFlag + 1;
			ret = sceJpegGetOutputInfo(
				static_cast<const unsigned char *>(rgbaBuf->m_base),
				jpegSize, -1, decodeMode, &output);
			if (ret < 0) {
				sceJpegFinishMJpeg();
				return ret;
			}
			break;
		case 0x201:
			sampling = 2;
			decodeMode = downscaleFlag + 1;
			ret = sceJpegGetOutputInfo(
				static_cast<const unsigned char *>(rgbaBuf->m_base),
				jpegSize, -1, decodeMode, &output);
			if (ret < 0) {
				sceJpegFinishMJpeg();
				return ret;
			}
			break;
		case 0x102:
			sampling = 3;
			decodeMode = downscaleFlag + 1;
			ret = sceJpegGetOutputInfo(
				static_cast<const unsigned char *>(rgbaBuf->m_base),
				jpegSize, -1, decodeMode, &output);
			if (ret < 0) {
				sceJpegFinishMJpeg();
				return ret;
			}
			break;
		default:
			sampling = (cs == 0x101) ? 1 : 0;
			break;
		}
	}

	*outWidth = ((output.imageWidth + scale - 1) / scale) * scale / scale;
	*outHeight = ((output.imageHeight + scale - 1) / scale) * scale / scale;

	if ((*outWidth) * (*outHeight) > 0x100000U || ycbcrBuf->m_size < output.outputBufferSize) {
		sceJpegFinishMJpeg();
		return 4;
	}

	WebBridgeMemBlock *coefBuf = NULL;
	if (output.coefBufferSize != 0) {
		coefBuf = WebBridgeMemBlock::Create(
			"SceSecondScreenExporterShrinkCoef", 2, output.coefBufferSize);
		if (coefBuf == NULL) {
			sceJpegFinishMJpeg();
			return 4;
		}
	}

	int decRet = sceJpegDecodeMJpegYCbCr(
		static_cast<const unsigned char *>(rgbaBuf->m_base),
		jpegSize,
		static_cast<unsigned char *>(ycbcrBuf->m_base),
		ycbcrBuf->m_size,
		decodeMode,
		coefBuf != NULL ? coefBuf->m_base : NULL,
		coefBuf != NULL ? coefBuf->m_size : 0);
	if (coefBuf != NULL)
		WebBridgeMemBlock::Destroy(coefBuf);

	if (decRet < 0) {
		sceJpegFinishMJpeg();
		return decRet;
	}
	if (decRet == 0) {
		sceJpegFinishMJpeg();
		return 6;
	}

	if (sampling == 4 || sampling == 2 || sampling == 3) {
		uint32_t w = (uint32_t)(decRet >> 16);
		uint32_t h = (uint32_t)(uint16_t)decRet;
		if (w >= 0x40 && w <= 0x7F0 && h >= 0x40 && h <= 0x440) {
			int cscSampling = (sampling == 2) ? 0x201 : ((sampling == 3) ? 0x102 : 0x202);
			decRet = sceJpegMJpegCsc(
				static_cast<unsigned char *>(rgbaBuf->m_base),
				static_cast<const unsigned char *>(ycbcrBuf->m_base),
				decRet,
				(*outWidth + 15) & ~15U,
				0,
				cscSampling);
		} else {
			decRet = 4;
		}
	} else if (sampling == 1) {
		decRet = sceJpegCsc(
			static_cast<unsigned char *>(rgbaBuf->m_base),
			static_cast<const unsigned char *>(ycbcrBuf->m_base),
			decRet,
			(*outWidth + 15) & ~15U,
			0,
			0x101);
	}

	if (decRet != 0) {
		sceJpegFinishMJpeg();
		return decRet;
	}
	ret = sceJpegFinishMJpeg();
	if (ret < 0)
		return ret;
	return 0;
}

static int ScaleAndRotateRgba(WebBridgeMemBlock *dstBuf, WebBridgeMemBlock *srcBuf,
			      uint32_t srcW, uint32_t srcH, uint32_t scale,
			      int orientation, uint32_t strideAlign,
			      uint32_t *outW, uint32_t *outH)
{
	if (scale == 1 && orientation >= 0 && orientation <= 1) {
		*outW = srcW;
		*outH = srcH;
		size_t copySize = srcBuf->m_size;
		if (dstBuf->m_size < copySize)
			copySize = dstBuf->m_size;
		sce_paf_memcpy(dstBuf->m_base, srcBuf->m_base, copySize);
		return 0;
	}

	uint32_t alignedW = ((srcW + scale - 1) / scale) * scale;
	uint32_t alignedH = ((srcH + scale - 1) / scale) * scale;
	uint32_t dstW, dstH;
	switch (orientation) {
	case 5:
	case 6:
	case 7:
	case 8:
		dstW = alignedH / scale;
		dstH = alignedW / scale;
		break;
	default:
		dstW = alignedW / scale;
		dstH = alignedH / scale;
		break;
	}

	*outW = dstW;
	*outH = dstH;

	ScaleContext ctx;
	ctx.scale = scale;
	ctx.orientation = (uint32_t)orientation;
	ctx.maxX = dstW - 1;
	ctx.maxY = dstH - 1;

	uint32_t srcStride = ((4 * srcW + strideAlign - 1) / strideAlign) * strideAlign;
	uint32_t dstStride = ((4 * dstW + strideAlign - 1) / strideAlign) * strideAlign;
	uint8_t *dstRow = static_cast<uint8_t *>(dstBuf->m_base);

	for (uint32_t y = 0; y < *outH; y++) {
		uint32_t *dstPx = reinterpret_cast<uint32_t *>(dstRow);
		for (uint32_t x = 0; x < *outW; x++) {
			*dstPx++ = AveragePixelBlock(
				static_cast<const uint8_t *>(srcBuf->m_base),
				srcStride, srcW, srcH, &ctx, x, y);
		}
		dstRow += dstStride;
	}
	return 0;
}

static int ShrinkJpeg(JobItem *job, WebBridgeMemBlock *srcBuf,
		      WebBridgeMemBlock *encBuf, WebBridgeMemBlock *decBuf,
		      SceSize srcSize, int orientation, SceSize maxSize,
		      bool allowReduction, SceSize *outSize)
{
	uint32_t scale = 1;
	int ret = 0;

	do {
		ret = CheckJobCanceled(job);
		if (ret != 0)
			break;

		sce_paf_memcpy(encBuf->m_base, srcBuf->m_base, srcSize);

		ret = CheckJobCanceled(job);
		if (ret != 0)
			break;

		uint32_t w = 0, h = 0;
		ret = DecodeJpeg(decBuf, encBuf, srcSize, scale, &w, &h);
		if (ret == 4) {
			if (!allowReduction)
				break;
			scale *= 2;
			continue;
		}
		if (ret != 0)
			break;

		ret = CheckJobCanceled(job);
		if (ret != 0)
			break;

		ret = ScaleAndRotateRgba(decBuf, encBuf, w, h, 1, orientation, 64, &w, &h);
		if (ret != 0)
			break;

		ret = CheckJobCanceled(job);
		if (ret != 0)
			break;

		*outSize = 0;
		int ctxSize = sceJpegEncoderGetContextSize();
		if (ctxSize < 0) {
			ret = ctxSize;
			break;
		}
		if (ctxSize == 0) {
			ret = 6;
			break;
		}
		char *ctx = new char[ctxSize];
		if (ctx == NULL) {
			ret = 6;
			break;
		}

		SceJpegEncoderInitParam encParam;
		encParam.size = sizeof(encParam);
		encParam.iFrameWidth = (int)((w + 15) & ~15U);
		encParam.iFrameHeight = (int)((h + 15) & ~15U);
		encParam.pixelFormat = SCE_JPEGENC_PIXEL_YCBCR420 | SCE_JPEGENC_PITCH_HW_CSC;
		encParam.pJpeg = decBuf->m_base;
		encParam.oJpegbufSize = decBuf->m_size;
		encParam.option = 1;
		ret = sceJpegEncoderInitWithParam(ctx, &encParam);
		if (ret < 0) {
			delete[] ctx;
			break;
		}

		if (w < 0x40 || w > 0x7F0 || h < 0x40 || h > 0x440) {
			ret = 4;
		} else {
			ret = sceJpegEncoderSetValidRegion(ctx, (int)w, (int)h);
			if (ret >= 0)
				ret = sceJpegEncoderSetCompressionRatio(ctx, 64);
			if (ret >= 0)
				ret = sceJpegEncoderSetHeaderMode(ctx, 0);
			if (ret >= 0)
				ret = sceJpegEncoderCsc(ctx, encBuf->m_base, decBuf->m_base,
							(int)((w + 15) & ~15U),
							SCE_JPEGENC_PIXEL_RGBA8888);
			if (ret >= 0) {
				int encLen = sceJpegEncoderEncode(ctx, encBuf->m_base);
				if (encLen < 0) {
					ret = encLen;
				} else {
					*outSize = (SceSize)encLen;
					ret = (encLen == 0) ? 6 : 0;
				}
			}
		}

		int endRet = sceJpegEncoderEnd(ctx);
		delete[] ctx;
		if (ret == 0)
			ret = endRet;
		if (ret != 0)
			break;

		if (*outSize <= maxSize) {
			sce_paf_memcpy(srcBuf->m_base, decBuf->m_base, *outSize);
			break;
		}
		if (!allowReduction) {
			ret = 4;
			break;
		}
		scale *= 2;
	} while (scale <= 8);

	return ret;
}

static int ShrinkPng(JobItem *job, WebBridgeMemBlock *srcBuf,
		     WebBridgeMemBlock *encBuf, WebBridgeMemBlock *decBuf,
		     SceSize srcSize, SceSize maxSize, SceSize *outSize)
{
	uint32_t scale = 2;
	int ret = 0;

	do {
		ret = CheckJobCanceled(job);
		if (ret != 0)
			break;

		sce_paf_memcpy(encBuf->m_base, srcBuf->m_base, srcSize);

		ret = CheckJobCanceled(job);
		if (ret != 0)
			break;

		int32_t rawW = 0, rawH = 0, format = 0;
		int decRet = scePngDec(decBuf->m_base, decBuf->m_size,
				       encBuf->m_base, srcSize,
				       &rawW, &rawH, &format);
		uint32_t w = 0, h = 0;
		if (decRet >= 0) {
			w = (uint32_t)rawW;
			h = (uint32_t)rawH;
			ret = (w * h <= 0x100000U) ? 0 : 4;
		} else {
			ret = (decRet == (int32_t)0x80690002 || decRet == (int32_t)0x80560101) ? 4 : 6;
		}
		if (ret != 0)
			break;

		ret = CheckJobCanceled(job);
		if (ret != 0)
			break;

		if (format == 1056) {
			sce_paf_memcpy(encBuf->m_base, decBuf->m_base, 4 * w * h);
			ret = 0;
		} else {
			ret = scePngConvertToRGBA(encBuf->m_base, decBuf->m_base, (int32_t)w, (int32_t)h, format);
		}
		if (ret != 0)
			break;

		ret = CheckJobCanceled(job);
		if (ret != 0)
			break;

		ret = ScaleAndRotateRgba(decBuf, encBuf, w, h, scale, 1, 1, &w, &h);
		if (ret != 0)
			break;

		ret = CheckJobCanceled(job);
		if (ret != 0)
			break;

		int encRet = scePngEnc(encBuf->m_base, decBuf->m_base, w, h, w, 3);
		SceSize encodedSize = 0;
		if (encRet >= 0) {
			encodedSize = (SceSize)encRet;
			ret = 0;
		} else {
			ret = encRet;
		}
		*outSize = encodedSize;
		if (ret != 0)
			break;

		if (encodedSize <= maxSize) {
			sce_paf_memcpy(srcBuf->m_base, encBuf->m_base, encodedSize);
			break;
		}
		scale *= 2;
	} while (scale <= 8);

	return ret;
}

static int ShrinkImage(JobItem *job, WebBridgeMemBlock *srcBuf, SceSize srcSize,
		       int format, uint32_t orientation, SceSize maxSize,
		       bool allowReduction, SceSize *outSize)
{
	if (maxSize >= srcSize && orientation <= 1) {
		*outSize = srcSize;
		return 0;
	}

	*outSize = 0;
	WebBridgeMemBlock *encBuf = WebBridgeMemBlock::Create(
		"SceSecondScreenExporterShrinkEnc", 2, 0x401000);
	if (encBuf == NULL)
		return 6;
	WebBridgeMemBlock *decBuf = WebBridgeMemBlock::Create(
		"SceSecondScreenExporterShrinkDec", 2, 0x401000);
	if (decBuf == NULL) {
		WebBridgeMemBlock::Destroy(encBuf);
		return 6;
	}

	int ret;
	if (format == 1) {
		ret = ShrinkJpeg(job, srcBuf, encBuf, decBuf, srcSize,
				 (int)orientation, maxSize, allowReduction, outSize);
	} else {
		ret = 6;
		if (orientation <= 1) {
			ret = allowReduction
				? ShrinkPng(job, srcBuf, encBuf, decBuf, srcSize, maxSize, outSize)
				: 4;
		}
	}

	WebBridgeMemBlock::Destroy(decBuf);
	WebBridgeMemBlock::Destroy(encBuf);
	if (ret != 0)
		return ret;
	if (maxSize < *outSize)
		return 4;
	return 0;
}

__attribute__((noinline)) static int StartWebExport(WebExporter **outExporter, JobItem *job,
			  WebView *view, const string &callback,
			  int format, size_t totalSize)
{
	RMutex::main_thread_mutex.Lock();
	*outExporter = NULL;
	if (job->IsCanceled()) {
		RMutex::main_thread_mutex.Unlock();
		return 1;
	}
	if (IsWaitDialogCanceled()) {
		RMutex::main_thread_mutex.Unlock();
		return 2;
	}

	WebExporterParam param;
	param.view = view;
	param.callback = callback;
	param.format = format;
	param.totalSize = totalSize;

	WebExporter *exp = WebExporter::Start(param);
	*outExporter = exp;
	int ret;
	if (exp != NULL)
		ret = OpenProgressDialog(0, (int)totalSize);
	else
		ret = 6;
	RMutex::main_thread_mutex.Unlock();
	return ret;
}

static int ExportBufferToWeb(JobItem *job, WebBridgeMemBlock *buf, size_t size,
			     WebView *view, const string &callback, int format)
{
	WebExporter *exporter = NULL;
	int ret = StartWebExport(&exporter, job, view, callback, format, size);
	if (ret != 0)
		return ret;

	size_t chunkMax = GetWebExporterChunkSize();
	size_t remain = size;
	int writeErr = 0;

	while (remain != 0) {
		size_t chunk = (chunkMax > remain) ? remain : chunkMax;
		size_t offset = size - remain;
		const uint8_t *ptr = static_cast<const uint8_t *>(buf->m_base) + offset;

		RMutex::main_thread_mutex.Lock();
		if (job->IsCanceled()) {
			RMutex::main_thread_mutex.Unlock();
			writeErr = 1;
			break;
		}
		if (IsWaitDialogCanceled()) {
			RMutex::main_thread_mutex.Unlock();
			writeErr = 2;
			break;
		}
		writeErr = WebExporter::Write(exporter, ptr, chunk);
		if (writeErr != 0) {
			RMutex::main_thread_mutex.Unlock();
			break;
		}
		UpdateProgressDialog((int)(offset + chunk));
		RMutex::main_thread_mutex.Unlock();
		remain -= chunk;
	}

	RMutex::main_thread_mutex.Lock();
	if (job->IsCanceled())
		writeErr = 1;
	else if (IsWaitDialogCanceled())
		writeErr = 2;
	WebExporter::Finish(exporter, writeErr);
	RMutex::main_thread_mutex.Unlock();
	return 0;
}

/* ---------- ExportFileJob ---------- */

class ExportFileJob : public WebBridgeJobItem {
public:
	ExportFileJob(const string &path, const ImageExportInfo &info,
		      bool reduction, uint32_t maxSize,
		      WebView *view, const string &callback,
		      FinishCallback cb, void *userdata)
		: WebBridgeJobItem("SceSecondScreenExportFileJob", cb, userdata),
		  m_path(path), m_info(info), m_reduction(reduction),
		  m_maxSize(maxSize), m_view(view), m_callback(callback)
	{
	}

	int Execute();
	virtual int Run();

	string m_path;
	ImageExportInfo m_info;
	bool m_reduction;
	uint32_t m_maxSize;
	WebView *m_view;
	string m_callback;
};

int ExportFileJob::Execute()
{
	if (IsCanceled())
		return 1;
	if (m_info.format != 1 && m_info.format != 2)
		return 5;
	if (m_info.width * m_info.height > 0x4000000U)
		return 4;

	SceOff fileSize = paf::LocalFile::GetFileSize(m_path.c_str());
	if (fileSize < 0)
		return (int)fileSize;
	if (fileSize == 0)
		return 6;
	if (fileSize > 0x400000)
		return 4;

	SceSize len = (SceSize)fileSize;
	WebBridgeMemBlock *work = WebBridgeMemBlock::Create(
		"SceSecondScreenExporterShrinkWork", 1, 0x401000);
	if (work == NULL)
		return 6;

	paf::LocalFile file;
	paf::File *fp = &file;
	paf::LocalFile::OpenArg arg;
	arg.filename = m_path.c_str();
	arg.flag = 1;
	arg.mode = 0x2000;
	int ret = fp->Open(&arg);
	if (ret != 0) {
		WebBridgeMemBlock::Destroy(work);
		return ret;
	}
	int rd = fp->Read(work->m_base, len);
	if (rd < 0) {
		fp->Close();
		WebBridgeMemBlock::Destroy(work);
		return rd;
	}
	if ((SceSize)rd != len) {
		fp->Close();
		WebBridgeMemBlock::Destroy(work);
		return 6;
	}
	ret = fp->Close();
	if (ret != 0) {
		WebBridgeMemBlock::Destroy(work);
		return ret;
	}

	SceSize outSize = 0;
	ret = ShrinkImage(this, work, len, m_info.format, m_info.orientation,
			  m_maxSize, m_reduction, &outSize);
	if (ret != 0) {
		WebBridgeMemBlock::Destroy(work);
		return ret;
	}
	ret = ExportBufferToWeb(this, work, outSize, m_view, m_callback, m_info.format);
	WebBridgeMemBlock::Destroy(work);
	return ret;
}

int ExportFileJob::Run()
{
	int ret = sceAppUtilPhotoMount();
	if (ret >= 0) {
		ret = Execute();
		sceAppUtilPhotoUmount();
	}
	return ret;
}

SharedPtr<JobItem> EnqueueExportFileJob(const string &path, const ImageExportInfo &info,
					bool reduction, uint32_t maxSize,
					WebView *view, const string &callback,
					WebBridgeJobItem::FinishCallback cb, void *userdata)
{
	if (maxSize == 0 || maxSize > 0x400000U)
		maxSize = 0x400000U;
	ExportFileJob *job = new ExportFileJob(
		path, info, reduction, maxSize, view, callback, cb, userdata);
	return EnqueueWebBridgeJob(job);
}

/* ---------- ExportMemJob ---------- */

class ExportMemJob : public WebBridgeJobItem {
public:
	ExportMemJob(WebBridgeMemBlock *memBlock, SceSize size, const ImageExportInfo &info,
		     bool reduction, uint32_t maxSize,
		     WebView *view, const string &callback,
		     FinishCallback cb, void *userdata)
		: WebBridgeJobItem("SceSecondScreenExportMemJob", cb, userdata),
		  m_memBlock(memBlock), m_size(size), m_info(info),
		  m_reduction(reduction), m_maxSize(maxSize),
		  m_view(view), m_callback(callback)
	{
	}

	virtual int Run();

	WebBridgeMemBlock *m_memBlock;
	SceSize m_size;
	ImageExportInfo m_info;
	bool m_reduction;
	uint32_t m_maxSize;
	WebView *m_view;
	string m_callback;
};

int ExportMemJob::Run()
{
	if (IsCanceled())
		return 1;
	if (m_info.format != 1 && m_info.format != 2)
		return 5;
	if (m_size > 0x400000U)
		return 4;
	if (m_info.width * m_info.height > 0x4000000U)
		return 4;

	SceSize outSize = 0;
	int ret = ShrinkImage(this, m_memBlock, m_size, m_info.format, m_info.orientation,
			      m_maxSize, m_reduction, &outSize);
	if (ret == 0)
		ret = ExportBufferToWeb(this, m_memBlock, outSize, m_view, m_callback, m_info.format);
	return ret;
}

SharedPtr<JobItem> EnqueueExportMemJob(WebBridgeMemBlock *memBlock, SceSize size,
				       const ImageExportInfo &info,
				       bool reduction, uint32_t maxSize,
				       WebView *view, const string &callback,
				       WebBridgeJobItem::FinishCallback cb, void *userdata)
{
	if (maxSize == 0 || maxSize > 0x400000U)
		maxSize = 0x400000U;
	ExportMemJob *job = new ExportMemJob(
		memBlock, size, info, reduction, maxSize, view, callback, cb, userdata);
	return EnqueueWebBridgeJob(job);
}
