/*
 * ScePhotoExport ConvertDxt1Job and performance timer: validates input images (including MPO
 * primary image extraction), decodes, resizes, rotates/flips per EXIF orientation, encodes to
 * DXT1, and saves the resulting DDS file.
 */
#define PAF_SHARED_PTR_NOINLINE_ASSIGN
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <file/localfile.h>
#include <image/image.h>
#include <allocator/heap_allocator.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <libkernel/libkernel.h>
#include "mpo_parser.h"
#include "photo_export.h"

using namespace paf;
using namespace paf::image;

namespace {

enum {
	DXT1_MAX_DIM = 1024,
	DXT1_TARGET_WIDTH = 960,
	DXT1_TARGET_HEIGHT = 544,
	DXT1_MIN_TEX_DIM = 4,

	PAF_IMAGE_ERR_FORMAT = (int)0x80AF0000,
	PAF_IMAGE_ERR_UNSUPPORTED_1 = (int)0x80AF0001,
	PAF_IMAGE_ERR_UNSUPPORTED_3 = (int)0x80AF0003,
	PAF_IMAGE_ERR_UNSUPPORTED_4 = (int)0x80AF0004,
	PAF_IMAGE_ERR_UNSUPPORTED_5 = (int)0x80AF0005,
	PAF_IMAGE_ERR_NOMEM = (int)0x80AF0007
};

void *mpoAllocCallback(SceSize size, void *userData)
{
	memory::HeapAllocator *heap = static_cast<memory::HeapAllocator *>(userData);
	if (heap != NULL)
		return heap->sce_paf_malloc(size);
	return sce_paf_malloc(size);
}

int mpoFreeCallback(void *ptr, void *userData)
{
	memory::HeapAllocator *heap = static_cast<memory::HeapAllocator *>(userData);
	if (heap != NULL)
		heap->sce_paf_free(ptr);
	else
		sce_paf_free(ptr);
	return 0;
}

static inline __attribute__((always_inline)) int32_t nextPow2TexDim(int32_t dim)
{
	if (dim <= DXT1_MIN_TEX_DIM)
		return DXT1_MIN_TEX_DIM;
	for (int shift = 10; shift >= 0; shift--) {
		int32_t p = 1 << shift;
		if (p == dim)
			return p;
		if (p < dim)
			return p * 2;
	}
	return 0;
}

} /* namespace */

ConvertDxt1Job::ConvertDxt1Job(PhotoExportSession *session, const string &srcPath,
			       const string &dstPath, int32_t orientation, int32_t fileType,
			       PhotoExportCompleteCallback callback, memory::HeapAllocator *heap)
	: job::JobItem("SceConvertDxt1", NULL),
	  m_session(session),
	  m_callback(callback),
	  m_srcPath(srcPath),
	  m_dstPath(dstPath),
	  m_orientation(orientation),
	  m_fileType(fileType),
	  m_heap(heap)
{
}

ConvertDxt1Job::~ConvertDxt1Job()
{
}

void ConvertDxt1Job::Cancel()
{
	job::JobItem::Cancel();
}

bool ConvertDxt1Job::isCanceledCb(void *userdata)
{
	return static_cast<ConvertDxt1Job *>(userdata)->IsCanceled();
}

ImageExtent ConvertDxt1Job::calcResizeExtent(const ImageExtent &origExtent, ImageFormat format)
{
	ImageExtent out;
	int32_t w = origExtent.w;
	int32_t h = origExtent.h;

	if (w <= DXT1_MAX_DIM && h <= DXT1_MAX_DIM)
		return origExtent;

	if (format == ImageFormat_Jpg) {
		for (int i = 0; i < 3; i++) {
			int32_t div = 2 << i;
			if ((w % div) != 0 || (h % div) != 0)
				break;
			int32_t sw = w / div;
			int32_t sh = h / div;
			if (sw <= DXT1_MAX_DIM && sh <= DXT1_MAX_DIM) {
				out.w = sw;
				out.h = sh;
				return out;
			}
		}
	}

	float fw = (float)w;
	float fh = (float)h;
	float scaleW = fw / (float)DXT1_TARGET_WIDTH;
	float scaleH = fh / (float)DXT1_TARGET_HEIGHT;

	int32_t rw = (int32_t)(fw / scaleW);
	int32_t rh = (int32_t)(fh / scaleW);
	if (rh <= 0)
		rh = 1;
	if (rw <= DXT1_TARGET_WIDTH && rh <= DXT1_TARGET_HEIGHT) {
		out.w = rw;
		out.h = rh;
		return out;
	}

	int32_t rw2 = (int32_t)(fw / scaleH);
	int32_t rh2 = (int32_t)(fh / scaleH);
	if (rw2 <= 0)
		rw2 = 1;
	if (rw2 <= DXT1_TARGET_WIDTH && rh2 <= DXT1_TARGET_HEIGHT) {
		out.w = rw2;
		out.h = rh2;
		return out;
	}
	out.w = rw2;
	out.h = rh2;
	return out;
}

int32_t ConvertDxt1Job::getMpoImageOffset(string path, int64_t *outOffset, size_t *outSize)
{
	MpoCallbacks cb;
	cb.alloc = mpoAllocCallback;
	cb.allocUserData = m_heap;
	cb.free = mpoFreeCallback;
	cb.freeUserData = m_heap;
	cb.read = NULL;
	cb.readUserData = NULL;

	*outOffset = 0;
	*outSize = 0;

	MpoParser *parser = NULL;
	int32_t err = mpoOpen(&parser, &cb, path.c_str());
	if (err == 0) {
		int idx = mpoFindPrimaryImage(parser);
		if (idx < 0)
			idx = 0;
		*outOffset = mpoGetImageOffset(parser, idx);
		if (*outOffset >= 0) {
			int sz = mpoGetImageSize(parser, idx);
			if (sz >= 0)
				*outSize = (size_t)sz;
			else
				err = sz;
		} else {
			err = (int32_t)*outOffset;
		}
		mpoClose(parser);
	}

	if (err != 0) {
		*outOffset = 0;
		*outSize = 0;
		err = PHOTO_EXPORT_ERR_FORMAT;
	}
	return err;
}

int ConvertDxt1Job::Run()
{
	PhotoExportPerfTimer timer(NULL);
	timer.Start();

	if (LocalFile::Exists(m_srcPath.c_str()) == 0)
		return PHOTO_EXPORT_ERR_NOT_FOUND;

	if (LocalFile::Exists(m_dstPath.c_str()) != 0)
		LocalFile::RemoveFile(m_dstPath.c_str());

	int32_t err = 0;
	int64_t fileOffset = 0;
	size_t fileSize = 0;

	ImageFormat format = Image::DetectFormat(m_srcPath.c_str(), 0, 0);
	switch (format) {
	case ImageFormat_None:
		return PHOTO_EXPORT_ERR_FORMAT;
	case ImageFormat_Png:
		if (m_fileType != 2)
			return PHOTO_EXPORT_ERR_UNSUPPORTED;
		break;
	case ImageFormat_Jpg:
		if (m_fileType == 1)
			break;
		if (m_fileType == 6) {
			err = getMpoImageOffset(m_srcPath, &fileOffset, &fileSize);
			if (err != 0)
				goto check_err;
			break;
		}
		return PHOTO_EXPORT_ERR_UNSUPPORTED;
	case ImageFormat_Tif:
		if (m_fileType != 5)
			return PHOTO_EXPORT_ERR_UNSUPPORTED;
		break;
	case ImageFormat_Gif:
		if (m_fileType != 3)
			return PHOTO_EXPORT_ERR_UNSUPPORTED;
		break;
	case ImageFormat_Bmp:
		if (m_fileType != 4)
			return PHOTO_EXPORT_ERR_UNSUPPORTED;
		break;
	default:
		break;
	}

	{
		common::SharedPtr<Image> srcImg =
			Image::Open(m_srcPath.c_str(), m_heap, format, fileOffset, fileSize);
		if (srcImg.get() == NULL)
			goto map_image_err;

		timer.Mark(0);
		srcImg->SetDecodeCancelFunc(isCanceledCb, this);
		ImageMode mode = srcImg->GetMode();
		ImageExtent origExt = srcImg->GetOriginalExtent();
		srcImg->GetCLUTSize();

		ImageExtent decExt;
		ImageExtent outExt;
		ImageRotateType rotType = ImageRotateType_None;
		ImageFlipType flipType = ImageFlipType_None;

		switch (m_orientation) {
		case 2:
			outExt = calcResizeExtent(origExt, format);
			decExt = outExt;
			flipType = ImageFlipType_LeftRight;
			break;
		case 3:
			outExt = calcResizeExtent(origExt, format);
			decExt = outExt;
			rotType = ImageRotateType_Degree180;
			break;
		case 4:
			outExt = calcResizeExtent(origExt, format);
			decExt = outExt;
			rotType = ImageRotateType_Degree180;
			flipType = ImageFlipType_LeftRight;
			break;
		case 5: {
			ImageExtent swapped(origExt.h, origExt.w);
			outExt = calcResizeExtent(swapped, format);
			decExt.w = outExt.h;
			decExt.h = outExt.w;
			rotType = ImageRotateType_Degree90;
			flipType = ImageFlipType_LeftRight;
			break;
		}
		case 6: {
			ImageExtent swapped(origExt.h, origExt.w);
			outExt = calcResizeExtent(swapped, format);
			decExt.w = outExt.h;
			decExt.h = outExt.w;
			rotType = ImageRotateType_Degree90;
			break;
		}
		case 7: {
			ImageExtent swapped(origExt.h, origExt.w);
			outExt = calcResizeExtent(swapped, format);
			decExt.w = outExt.h;
			decExt.h = outExt.w;
			rotType = ImageRotateType_Degree270;
			flipType = ImageFlipType_LeftRight;
			break;
		}
		case 8: {
			ImageExtent swapped(origExt.h, origExt.w);
			outExt = calcResizeExtent(swapped, format);
			decExt.w = outExt.h;
			decExt.h = outExt.w;
			rotType = ImageRotateType_Degree270;
			break;
		}
		default:
			outExt = calcResizeExtent(origExt, format);
			decExt = outExt;
			break;
		}

		ImageExtent texExt(nextPow2TexDim(outExt.w), nextPow2TexDim(outExt.h));

		common::SharedPtr<Image> rgbaImg;
		common::SharedPtr<Image> resizedImg;

		if (mode == ImageMode_RGBA8888) {
			if (origExt == decExt) {
				resizedImg = srcImg;
			} else {
				if (!srcImg->SetDecExtent(decExt, ImageResizeType_Lanczos3Filter))
					goto map_image_err;
				timer.Mark(2);
				resizedImg = srcImg;
			}
		} else {
			rgbaImg = srcImg->ConvertMode(ImageMode_RGBA8888,
						      ImageConvertModeType_Default);
			if (rgbaImg.get() == NULL)
				goto map_image_err;
			timer.Mark(1);
			if (origExt != decExt) {
				resizedImg = rgbaImg->Resize(decExt,
							     ImageResizeType_Lanczos3Filter);
				if (resizedImg.get() == NULL)
					goto map_image_err;
				timer.Mark(2);
			} else {
				resizedImg = rgbaImg;
			}
		}

		common::SharedPtr<Image> rotatedImg;
		if (rotType != ImageRotateType_None)
			rotatedImg = resizedImg->Rotate(rotType);
		else
			rotatedImg = resizedImg;
		if (rotatedImg.get() == NULL)
			goto map_image_err;

		common::SharedPtr<Image> flippedImg;
		if (flipType != ImageFlipType_None)
			flippedImg = rotatedImg->Flip(flipType);
		else
			flippedImg = rotatedImg;
		if (flippedImg.get() == NULL)
			goto map_image_err;

		common::SharedPtr<Image> dxtImg =
			flippedImg->ConvertMode(ImageMode_DXT1, ImageConvertModeType_LowQuality);
		if (dxtImg.get() == NULL)
			goto map_image_err;
		timer.Mark(7);

		ImageBuffer buf = dxtImg->ToBuffer(true);
		timer.Mark(8);
		if (buf.buff != NULL) {
			if (Image::SaveAsDds(m_dstPath.c_str(), buf.buff, (uint32_t)texExt.w,
					     texExt, ImageMode_DXT1, 6, NULL) == 0)
				err = PHOTO_EXPORT_ERR_FAILED;
			timer.Mark(9);
		} else {
			err = PHOTO_EXPORT_ERR_FAILED;
		}

		m_result.imageWidth = outExt.w;
		m_result.imageHeight = outExt.h;
		m_result.texWidth = texExt.w;
		m_result.texHeight = texExt.h;
		timer.End();
		timer.Print();
	}

check_err:
	if (err == PHOTO_EXPORT_ERR_FAILED)
		goto map_image_err;
	return err;

map_image_err:
	switch (Image::GetErrorType()) {
	case PAF_IMAGE_ERR_FORMAT:
		err = PHOTO_EXPORT_ERR_FORMAT;
		break;
	case PAF_IMAGE_ERR_UNSUPPORTED_1:
	case PAF_IMAGE_ERR_UNSUPPORTED_3:
	case PAF_IMAGE_ERR_UNSUPPORTED_4:
	case PAF_IMAGE_ERR_UNSUPPORTED_5:
		err = PHOTO_EXPORT_ERR_UNSUPPORTED;
		break;
	case PAF_IMAGE_ERR_NOMEM:
		err = PHOTO_EXPORT_ERR_NOMEM;
		break;
	default:
		err = PHOTO_EXPORT_ERR_INTERNAL;
		break;
	}
	m_result.imageWidth = 0;
	m_result.imageHeight = 0;
	m_result.texWidth = 0;
	m_result.texHeight = 0;
	return err;
}

void ConvertDxt1Job::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(m_session, result, m_result);
}
