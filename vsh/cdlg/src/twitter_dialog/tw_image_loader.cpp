/*
 * SceTwitterDialogPlugin: HTTP/local image loader and PAF Surface decoder.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/string.h>
#include <buffer/buffer.h>
#include <file/localfile.h>
#include <image/image.h>
#include <graphics/surface/surface.h>
#include "tw_lx_api.h"
#include "tw_image_loader.h"

using namespace paf;

#define TW_IMG_ERR_OPEN_FAIL		((SceInt32)0x80107D8D)
#define TW_IMG_ERR_CLUT_FAIL		((SceInt32)0x80107D8E)
#define TW_IMG_ERR_UNSUPPORTED_FMT	((SceInt32)0x80107D90)
#define TW_IMG_ERR_FILE_TOO_LARGE	((SceInt32)0x80107D91)
#define TW_IMG_ERR_DIM_TOO_LARGE	((SceInt32)0x80107D92)
#define TW_IMG_ERR_BAD_EXT		((SceInt32)0x80107D93)

static graph::SurfacePool *s_twitterSurfacePool = NULL;

/* Adapter exposing TwJobItem::IsCanceled() as LxAbortCondition */
class TwJobAbortAdapter : public StateCheck {
public:
	explicit TwJobAbortAdapter(TwJobItem *job) : m_job(job) {}
	virtual ~TwJobAbortAdapter() {}
	virtual int IsReady() { return (m_job != NULL) ? (int)m_job->IsJobCanceled() : 0; }

	TwJobItem *m_job;
};

static void TwIntersectImageRect(image::ImageRect &dst, const image::ImageRect &clip)
{
	int32_t left = dst.origin.x;
	int32_t top = dst.origin.y;
	int32_t right = dst.origin.x + dst.extent.w;
	int32_t bottom = dst.origin.y + dst.extent.h;
	int32_t clipRight = clip.origin.x + clip.extent.w;
	int32_t clipBottom = clip.origin.y + clip.extent.h;

	if (left < clip.origin.x)
		left = clip.origin.x;
	if (top < clip.origin.y)
		top = clip.origin.y;
	if (right > clipRight)
		right = clipRight;
	if (bottom > clipBottom)
		bottom = clipBottom;
	dst.origin.x = left;
	dst.origin.y = top;
	dst.extent.w = right - left;
	dst.extent.h = bottom - top;
}

bool TwIsSupportedImagePath(const char *path)
{
	char ext[8];
	SceSize len = sceClibStrnlen(path, 0x100);
	const char *end = path + len;

	if (len >= 4) {
		sceClibStrncpy(ext, end - 4, 5);
		if (sceClibStrncasecmp(ext, ".jpg", 5) == 0 ||
		    sceClibStrncasecmp(ext, ".png", 5) == 0)
			return true;
	}
	if (len >= 5) {
		sceClibStrncpy(ext, end - 5, 6);
		if (sceClibStrncasecmp(ext, ".jpeg", 6) == 0)
			return true;
	}
	return false;
}

SceInt32 TwLoadImageSurfaceImpl(intrusive_ptr<graph::Surface> &outSurface,
				const char *pathOrUrl,
				const graph::Surface::LoadOption &option,
				TwJobItem *job,
				memory::HeapAllocator *allocator)
{
	common::SharedPtr<Buffer> httpBuf;
	common::SharedPtr<image::Image> img;
	SceInt32 ret = 0;

	if (sce_paf_strncmp(pathOrUrl, "http:", 5) == 0 ||
	    sce_paf_strncmp(pathOrUrl, "https:", 6) == 0) {
		for (int retries = 1; retries >= 0; --retries) {
			TwJobAbortAdapter jobAbort(job);
			LxTimeoutAbortCondition timeoutAbort(&jobAbort, 5000000LL);

			ret = LxHttpDownloadUrl(pathOrUrl, allocator, httpBuf, &timeoutAbort,
						(SceUInt64)-1);
			if (ret >= 0)
				break;
			if (ret == (SceInt32)0xA000070D)
				return ret;
			if (retries != 0) {
				TwJobAbortAdapter sleepAbort(job);

				LxSleepAbortable(2000, &sleepAbort);
			} else {
				return ret;
			}
		}
		img = image::Image::Open(httpBuf, allocator, image::ImageFormat_None);
	} else {
		if (!TwIsSupportedImagePath(pathOrUrl))
			return TW_IMG_ERR_BAD_EXT;

		int32_t openErr = 0;
		common::SharedPtr<File> file = LocalFile::Open(pathOrUrl, 1, 0x800, &openErr);

		if (openErr != 0 || file.get() == NULL)
			return TW_IMG_ERR_OPEN_FAIL;
		if (file->GetFileSize() > 0x200000)
			return TW_IMG_ERR_FILE_TOO_LARGE;

		image::ImageFormat fmt = image::Image::DetectFormat(file, 0, 0);

		if (fmt != image::ImageFormat_Png && fmt != image::ImageFormat_Jpg)
			return TW_IMG_ERR_UNSUPPORTED_FMT;
		img = image::Image::Open(file, allocator, fmt, 0, 0);
	}

	if (img.get() == NULL)
		return TW_IMG_ERR_OPEN_FAIL;

	common::SharedPtr<image::Image> preConvHolder;

	if (option.scale.w > 0 && option.scale.h > 0 &&
	    (uint32_t)option.resize_type >= 2U) {
		preConvHolder = img;
		img = img->ConvertMode(ImageMode_RGBA8888, image::ImageConvertModeType_Default);
	}

	image::ImageExtent ext = img->GetExtent();

	if (ext.w > 1980 || ext.h > 1080)
		return TW_IMG_ERR_DIM_TOO_LARGE;

	image::ImageRect rect(0, 0, ext.w, ext.h);

	if (option.sub_rect.extent.w > 0 && option.sub_rect.extent.h > 0) {
		TwIntersectImageRect(rect, option.sub_rect);
		if (rect.extent.w <= 0 || rect.extent.h <= 0)
			return ret;
		img->SetDecSubRect(rect);
		ext.w = rect.extent.w;
		ext.h = rect.extent.h;
	}

	common::SharedPtr<image::Image> resizeHolder;

	if (option.scale.w > 0 && option.scale.h > 0) {
		int32_t dstW = option.scale.w;
		int32_t dstH = option.scale.h;

		if (option.keep_aspect) {
			float srcAspect = (float)ext.w / (float)ext.h;
			float dstAspect = (float)dstW / (float)dstH;
			float outW;
			float outH;

			if (dstAspect <= srcAspect) {
				outW = (float)dstW;
				outH = outW / srcAspect;
				if (outH < 1.0f)
					outH = 1.0f;
			} else {
				outH = (float)dstH;
				outW = srcAspect * outH;
				if (outW < 1.0f)
					outW = 1.0f;
			}
			dstW = (int32_t)outW;
			dstH = (int32_t)outH;
		}
		image::ImageExtent targetExt;

		targetExt.w = dstW;
		targetExt.h = dstH;
		if (preConvHolder.get() != NULL) {
			resizeHolder = img;
			img = img->Resize(targetExt, option.resize_type);
		} else {
			img->SetDecExtent(targetExt, option.resize_type);
		}
	}

	common::SharedPtr<image::Image> rotateHolder;

	if (option.rotate_type != 0) {
		rotateHolder = img;
		img = img->Rotate((image::ImageRotateType)option.rotate_type);
	}

	common::SharedPtr<image::Image> flipHolder;

	if (option.flip_type != 0) {
		flipHolder = img;
		img = img->Flip((image::ImageFlipType)option.flip_type);
	}

	common::SharedPtr<image::Image> modeHolder;

	if (option.image_order != ImageOrder_NONE) {
		modeHolder = img;
		img = img->ConvertMode((ImageMode)option.image_order,
				       (image::ImageConvertModeType)option.image_order_param);
	}

	common::SharedPtr<image::Image> edgeHolder;

	if (option.extlines != 0) {
		edgeHolder = img;
		img = img->CopyWithEdge(option.extlines);
	}

	ImageOrder order = img->GetOrder();

	if (order == ImageOrder_Linear && option.surface_order == ImageOrder_Tiled)
		order = ImageOrder_Tiled;

	image::ImageExtent finalExt = img->GetExtent();
	image::ImagePoint arrSize = img->GetArraySize();
	int32_t numLevels = (arrSize.x > 1) ? arrSize.x : 1;
	int32_t level = (numLevels == 1) ? -1 : 0;

	outSurface = new graph::Surface(
		s_twitterSurfacePool, finalExt.w, finalExt.h, img->GetMode(), order, arrSize.y,
		option.align_bytes, 0, numLevels, false);
	if (outSurface.get() == NULL || outSurface->GetMemory() == NULL)
		return (SceInt32)0x80107D8F;

	image::ImagePoint pos;

	pos.x = 0;
	pos.y = 0;
	while (pos.x < numLevels) {
		img->SetArrayPos(pos);
		image::ImageBuffer buf = img->ToBuffer(true);

		if (buf.buff == NULL)
			return img->GetDecErrorType();

		SceInt32 copyRet = outSurface->Copy(0, buf.buff, img->GetOrder(),
						    img->GetMemPitch(pos.x), level);

		if (copyRet < 0)
			return copyRet;
		outSurface->FillPadding(0, NULL, level);
		++level;
		++pos.x;
	}

	ImageMode mode = img->GetMode();

	if (mode == ImageMode_index4 || mode == ImageMode_index8) {
		image::ImageBuffer clutBuf = img->ToCLUTBuffer(true);

		if (clutBuf.buff == NULL) {
			if (mode == ImageMode_index8)
				return TW_IMG_ERR_CLUT_FAIL;
		} else if (img->GetCLUTMode() == ImageMode_RGBA8888) {
			intrusive_ptr<graph::SurfaceCLUT> clut(new graph::SurfaceCLUT(
				s_twitterSurfacePool, ImageMode_RGBA8888,
				(int32_t)(clutBuf.size >> 2)));

			if (clut.get() != NULL && clut->GetCLUT() != NULL) {
				SceInt32 clutRet = ScePafGraphics_F4986A3A(clut.get(),
									   clutBuf.buff);

				if (clutRet < 0)
					return clutRet;
				outSurface->AttachCLUT(clut);
			}
		}
	}
	return 0;
}

SceInt32 TwLoadImageSurface(intrusive_ptr<graph::Surface> &outSurface,
			    const char *pathOrUrl,
			    const graph::Surface::LoadOption &option,
			    TwJobItem *job)
{
	return TwLoadImageSurfaceImpl(outSurface, pathOrUrl, option, job, NULL);
}
