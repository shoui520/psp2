/*
 * SceCamImportDialogPlugin: PhotoExport, GPS EXIF metadata helpers, and
 * ImageEncodeJobItem::Run() bridging SceCameraCore to ScePictureFileCreator
 * (0x81008D08..0x8100B63F).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/processmgr.h>
#include <libkernel/libkernel.h>
#include <modulemgr/module_info.h>
#include <std/string>
#include <std/string.h>
#include <std/stdio.h>
#include <file/localfile.h>
#include <dir/dir.h>
#include <rtc/rtc.h>
#include <graphics/surface/surface.h>

extern "C" {
#include <libsfmt19937.h>
int ScePhotoExport_2EFB7250(const void *param, int type, void *workBuf, void *cancelCb,
			    void *cancelArg, int reserved, int flag, void *outResult);
}

#include "camera_core.h"
#include "picture_file_creator.h"
#include "picture_file_creator_internal.h"

using namespace paf;
using namespace paf::graph;

/* PhotoExport singleton state (off_8101B030) */
struct PhotoExportManager {
	bool canceled;
	uint8_t *workBuffer;
};

/* ScePhotoExport_2EFB7250 parameter block (1096 bytes) */
struct PhotoExportFromFileParam {
	char filePath[1024];
	SceUInt swVersion;
	SceUInt32 reservedWords[3];
	SceUInt32 exportFlag;
	uint8_t tailPadding[52];
};

/* ScePhotoExport_2EFB7250 output block (1032 bytes) */
struct PhotoExportFromFileResult {
	uint8_t headerData[1024];
	uint64_t photoId;
};

static PhotoExportManager *s_photoExportMgr = NULL;	/* off_8101B030 */
static const char *s_photoBaseDir = "photo0:/CAMERA/";	/* off_8101B034 */
static const char *s_extJpg = "jpg";			/* off_8101B038 */
static const char *s_extBmp = "bmp";			/* off_8101B03C */
static const char *s_extDat = "dat";			/* off_8101B040 */
static uint8_t s_creatorTermState = 0;

/* 0x81008D08 */
__attribute__((noinline)) void PhotoExportTerm(void)
{
	if (s_photoExportMgr != NULL) {
		if (s_photoExportMgr->workBuffer != NULL) {
			delete[] s_photoExportMgr->workBuffer;
			s_photoExportMgr->workBuffer = NULL;
		}
		delete s_photoExportMgr;
		s_photoExportMgr = NULL;
	}
}

/* 0x81008D48 */
__attribute__((noinline)) int PhotoExportInit(void)
{
	if (s_photoExportMgr != NULL)
		return CAMERA_CORE_ERROR_INVALID_STATE;

	PhotoExportManager *mgr = new PhotoExportManager();
	if (mgr != NULL) {
		mgr->canceled = false;
		mgr->workBuffer = NULL;
	}
	s_photoExportMgr = mgr;
	if (mgr == NULL || (mgr->workBuffer = new uint8_t[0x10000]) == NULL) {
		if (s_photoExportMgr != NULL) {
			if (s_photoExportMgr->workBuffer != NULL) {
				delete[] s_photoExportMgr->workBuffer;
				s_photoExportMgr->workBuffer = NULL;
			}
			delete s_photoExportMgr;
			s_photoExportMgr = NULL;
		}
		return CAMERA_CORE_ERROR_OUT_OF_MEMORY;
	}
	return 0;
}

/* 0x81008DD8 */
__attribute__((noinline)) PhotoExportManager *PhotoExportGetInstance(void)
{
	return s_photoExportMgr;
}

/* 0x81008F64 */
static int PhotoExportCancelCallback(void *arg)
{
	PhotoExportManager *mgr = static_cast<PhotoExportManager *>(arg);
	if (mgr != NULL)
		return mgr->canceled ? 1 : 0;
	return 0;
}

/* 0x81008DE6 */
__attribute__((noinline)) int PhotoExportRegisterFile(PhotoExportManager *mgr,
						      const char *filePath, uint64_t *outPhotoId)
{
	(void)mgr;
	if (filePath == NULL || outPhotoId == NULL)
		return CAMERA_CORE_ERROR_INVALID_ARGUMENT;

	*outPhotoId = (uint64_t)-1;

	SceKernelSystemSwVersion fwInfo;
	sce_paf_memset(&fwInfo, 0, sizeof(fwInfo));

	uint8_t *workBuf = new uint8_t[0x10000];
	PhotoExportFromFileParam *param = new PhotoExportFromFileParam();
	PhotoExportFromFileResult *result = new PhotoExportFromFileResult();
	int ret;

	if (workBuf != NULL && param != NULL && result != NULL) {
		sce_paf_memset(param, 0, sizeof(*param));
		sce_paf_memset(result, 0, sizeof(*result));
		fwInfo.size = sizeof(fwInfo);
		ret = sceKernelGetSystemSwVersion(&fwInfo);
		if (ret == 0) {
			sce_paf_strncpy(param->filePath, filePath, sizeof(param->filePath));
			param->filePath[sizeof(param->filePath) - 1] = '\0';
			param->swVersion = fwInfo.version;
			param->exportFlag = 1;
			ret = ScePhotoExport_2EFB7250(param, 1, workBuf,
						      (void *)PhotoExportCancelCallback, NULL, 0, 1,
						      result);
			if (ret == (int)0x80101A0B) {
				ret = CAMERA_CORE_ERROR_EXPORT_NO_SPACE;
			} else if (ret == 0) {
				*outPhotoId = result->photoId;
			}
		}
	} else {
		ret = CAMERA_CORE_ERROR_OUT_OF_MEMORY;
	}

	if (workBuf != NULL)
		delete[] workBuf;
	if (param != NULL)
		delete param;
	if (result != NULL)
		delete result;

	if (ret != 0)
		*outPhotoId = (uint64_t)-1;
	return ret;
}

/* 0x81009A8C */
static __attribute__((noinline)) int ExportPhotoToDatabase(const char *srcPath, int format,
							   rtc::Tick localTick,
							   uint64_t *outPhotoId)
{
	rtc::DateTime dt;
	int ret = rtc::ConvertTickToDateTime(&localTick, &dt, NULL);
	if (ret != 0)
		return ret;

	char subDir[4];
	subDir[0] = '\0';
	subDir[1] = '\0';
	subDir[2] = '\0';
	subDir[3] = '\0';

	SceSfmt19937Context sfmt;
	sceSfmt19937InitGenRand(&sfmt, dt.microsecond);
	for (int i = 0; i < 2; ++i)
		subDir[i] = (char)((sceSfmt19937GenRand32(&sfmt) % 10u) + 'b');
	subDir[2] = '\0';

	char dirPath[64];
	sce_paf_memset(dirPath, 0, sizeof(dirPath));
	sce_paf_snprintf(dirPath, sizeof(dirPath), "%s%s", s_photoBaseDir, subDir);
	dirPath[sizeof(dirPath) - 1] = '\0';

	if (!Dir::IsExist(dirPath)) {
		ret = Dir::Create(dirPath, 6);
		if (ret != 0)
			return ret;
	}

	const char *ext = s_extDat;
	if (format == PIC_FORMAT_JPEG)
		ext = s_extJpg;
	else if (format == PIC_FORMAT_BMP)
		ext = s_extBmp;

	char stamp[64];
	sce_paf_memset(stamp, 0, sizeof(stamp));
	sce_paf_snprintf(stamp, sizeof(stamp), "%04d-%02d-%02d-%02d%02d%02d",
			 dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second);
	stamp[sizeof(stamp) - 1] = '\0';

	char dstPath[64];
	sce_paf_memset(dstPath, 0, sizeof(dstPath));
	int suffix;
	for (suffix = 0; suffix <= 9; ++suffix) {
		if (suffix != 0)
			sce_paf_snprintf(dstPath, sizeof(dstPath), "%s/%s_%d.%s",
					 dirPath, stamp, suffix, ext);
		else
			sce_paf_snprintf(dstPath, sizeof(dstPath), "%s/%s.%s",
					 dirPath, stamp, ext);
		dstPath[sizeof(dstPath) - 1] = '\0';
		if (!LocalFile::Exists(dstPath))
			break;
	}
	if (suffix > 9)
		return CAMERA_CORE_ERROR_FULL;

	ret = LocalFile::RenameFile(srcPath, dstPath);
	if (ret != 0)
		return ret;

	PhotoExportManager *mgr = PhotoExportGetInstance();
	if (mgr == NULL)
		return CAMERA_CORE_ERROR_GENERIC;

	sceKernelGetProcessTimeWide();
	ret = PhotoExportRegisterFile(mgr, dstPath, outPhotoId);
	sceKernelGetProcessTimeWide();
	return ret;
}

/* 0x8100B0FC */
static __attribute__((noinline)) int PictureExifSetGpsDateTime(PictureExifGpsData *gps,
							       rtc::Tick utcTick)
{
	if (gps == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;

	rtc::DateTime dt;
	int ret = rtc::ConvertTickToDateTime(&utcTick, &dt, NULL);
	if (ret != 0)
		return ret;

	gps->timeStamp.value[0].numerator = dt.hour;
	gps->timeStamp.value[0].denominator = 1;
	gps->timeStamp.value[1].numerator = dt.minute;
	gps->timeStamp.value[1].denominator = 1;
	gps->timeStamp.value[2].numerator = dt.second;
	gps->timeStamp.value[2].denominator = 1;
	gps->timeStamp.present = true;

	char dateBuf[11];
	sce_paf_snprintf(dateBuf, sizeof(dateBuf), "%04d:%02d:%02d", dt.year, dt.month, dt.day);
	dateBuf[10] = '\0';
	gps->dateStamp.Set(string(dateBuf));
	return 0;
}

/* 0x8100B1F0 */
static __attribute__((noinline)) int PictureExifSetGpsImgDirection(PictureExifGpsData *gps,
								   const char *ref, float heading)
{
	if (gps == NULL || ref == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;

	PictureExifRational dirVal;
	dirVal.numerator = static_cast<uint32_t>(static_cast<int>(heading * 100.0f)) % 36000u;
	dirVal.denominator = 100;
	gps->imgDirection.Set(dirVal);
	gps->imgDirectionRef.Set(string(ref));
	return 0;
}

/* 0x8100B2C0 */
static __attribute__((noinline)) int ConvertDegToDms(double deg, PictureExifRational outDms[3])
{
	if (outDms == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;

	double absDeg = (deg >= 0.0) ? deg : -deg;
	uint32_t degrees = static_cast<uint32_t>(absDeg);
	double frac = absDeg - static_cast<double>(degrees);
	uint32_t minutes = static_cast<uint32_t>(frac * 60.0);
	uint32_t milliSec = static_cast<uint32_t>(
		(frac - static_cast<double>(minutes) / 60.0) * 3600000.0 + 0.5);

	outDms[0].numerator = degrees;
	outDms[0].denominator = 1;
	outDms[1].numerator = minutes;
	outDms[1].denominator = 1;
	outDms[2].numerator = milliSec;
	outDms[2].denominator = 1000;
	return 0;
}

/* 0x8100B356 */
static __attribute__((noinline)) int PictureExifSetGpsLatLon(PictureExifGpsData *gps,
							     const char *datum, double lat,
							     double lon)
{
	if (gps == NULL || datum == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;

	PictureExifRational latDms[3];
	PictureExifRational lonDms[3];
	sce_paf_memset(latDms, 0, sizeof(latDms));
	sce_paf_memset(lonDms, 0, sizeof(lonDms));

	if ((ConvertDegToDms(lat, latDms) | ConvertDegToDms(lon, lonDms)) != 0)
		return PIC_CREATOR_ERROR_GENERIC;

	for (int i = 0; i < 3; ++i)
		gps->latitude.value[i] = latDms[i];
	gps->latitude.present = true;
	gps->latRef.Set(string((lat >= 0.0) ? "N" : "S"));

	for (int i = 0; i < 3; ++i)
		gps->longitude.value[i] = lonDms[i];
	gps->longitude.present = true;
	gps->lonRef.Set(string((lon >= 0.0) ? "E" : "W"));

	gps->mapDatum.Set(string(datum));
	return 0;
}

/* 0x8100B56A */
static __attribute__((noinline)) int PictureExifSetGpsAltitude(PictureExifGpsData *gps, double alt)
{
	if (gps == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;

	double absAlt = (alt < 0.0) ? -alt : alt;
	gps->altitudeRef.Set((alt < 0.0) ? 1 : 0);
	PictureExifRational altVal;
	altVal.numerator = static_cast<uint32_t>(absAlt);
	altVal.denominator = 1;
	gps->altitude.Set(altVal);
	return 0;
}

/* 0x8100B5C6 */
static __attribute__((noinline)) int PictureMakerNoteSetLocationAccuracy(
	PictureMakerNote *makerNote, double horizontalAccuracy)
{
	if (makerNote == NULL)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;
	if (horizontalAccuracy < 0.0 || horizontalAccuracy >= 2147483.0)
		return PIC_CREATOR_ERROR_INVALID_ARGUMENT;

	PictureMakerNoteGeoPair pair;
	pair.first = static_cast<int32_t>(horizontalAccuracy * 1000.0);
	pair.second = 1000;
	makerNote->locationAccuracy.Set(pair);
	return 0;
}

/* 0x81009CA2 */
static __attribute__((noinline)) int PopulateExifMetadata(const CameraFrameInfo *frameInfo,
							  const CameraLocationInfo *location,
							  const CameraPhotoMeta *photoMeta,
							  rtc::Tick localTick,
							  PictureExifData *exif)
{
	if (exif == NULL)
		return 0;

	int ret = pictureExifInitDefaults(exif);
	if (ret != 0)
		return ret;

	pictureExifSetDateTime(exif, localTick);

	if (photoMeta != NULL) {
		if (!photoMeta->make.empty())
			exif->make.Set(photoMeta->make);
		if (!photoMeta->model.empty())
			exif->model.Set(photoMeta->model);
		if (!photoMeta->software.empty())
			exif->software.Set(photoMeta->software);
		if (photoMeta->isSelfie)
			exif->customRendered.Set(1);
	}

	if (location != NULL)
		exif->orientation.Set(static_cast<SceUInt16>(location->exifOrientation));

	if (frameInfo != NULL) {
		exif->pixelXDimension.Set(static_cast<SceUInt32>(frameInfo->cropWidth));
		exif->pixelYDimension.Set(static_cast<SceUInt32>(frameInfo->cropHeight));
	}

	if (exif->makerNote != NULL) {
		ret = pictureMakerNoteInit(exif->makerNote);
		if (ret != 0)
			return ret;
		if (frameInfo != NULL) {
			const char *srcStr = NULL;
			if (frameInfo->deviceId == CAMERA_CORE_DEVICE_FRONT)
				srcStr = "1";
			else if (frameInfo->deviceId == CAMERA_CORE_DEVICE_REAR)
				srcStr = "2";
			if (srcStr != NULL)
				exif->makerNote->photoSourceInfo.Set(string(srcStr));
		}
	}

	PictureExifGpsData *gps = static_cast<PictureExifGpsData *>(exif->gpsData);
	if (gps != NULL && location != NULL) {
		bool hasLatLon = false;
		bool hasAlt = false;
		bool hasAnyGps = false;

		if (location->latitude > -9998.0 && location->longitude > -9998.0 &&
		    PictureExifSetGpsLatLon(gps, "WGS-84", location->latitude,
					    location->longitude) == 0) {
			hasLatLon = true;
			hasAnyGps = true;
			if (exif->makerNote != NULL && location->horizontalAccuracy > -9998.0f)
				PictureMakerNoteSetLocationAccuracy(exif->makerNote,
								    location->horizontalAccuracy);
		}
		if (location->altitude > -9998.0 &&
		    PictureExifSetGpsAltitude(gps, location->altitude) == 0) {
			hasAlt = true;
			hasAnyGps = true;
		}
		if (hasLatLon)
			gps->measureMode.Set(string(hasAlt ? "3" : "2"));
		if ((location->heading > -9998.0f &&
		     PictureExifSetGpsImgDirection(gps, "T", location->heading) == 0) ||
		    hasAnyGps) {
			if (location->utcTimestamp != 0)
				PictureExifSetGpsDateTime(gps, location->utcTimestamp);
			gps->version.value[0] = 2;
			gps->version.value[1] = 2;
			gps->version.value[2] = 0;
			gps->version.value[3] = 0;
			gps->version.present = true;
		}
	}

	return 0;
}

/* 0x8100A384 */
static int CheckEncodeJobCanceled(void *userData)
{
	ImageEncodeJobItem *job = static_cast<ImageEncodeJobItem *>(userData);
	return (job != NULL && job->IsCanceled()) ? 1 : 0;
}

/* 0x8100AE0A */
__attribute__((noinline)) int PictureFileCreatorTerm(void)
{
	s_creatorTermState = 0;
	return 0;
}

/* 0x81009FA8 */
int ImageEncodeJobItem::Run()
{
	if (m_input.surface.get() == NULL)
		return CAMERA_CORE_ERROR_INVALID_ARGUMENT;

	if (m_option.destination == 0) {
		if (m_option.filePath == NULL)
			return CAMERA_CORE_ERROR_INVALID_ARGUMENT;
	} else if (m_option.destination == 1) {
		if (m_option.outputBuffer == NULL || m_option.outputBufferSize == 0)
			return CAMERA_CORE_ERROR_INVALID_ARGUMENT;
	}

	PictureSourceInfo mainSrc;
	PictureSourceInfo overlaySrc;
	PictureEncodeConfig config;
	PictureCreateInput createIn;
	PictureCreateOutput createOut;

	sce_paf_memset(&mainSrc, 0, sizeof(mainSrc));
	mainSrc.pixelFormat = -1;
	sce_paf_memset(&overlaySrc, 0, sizeof(overlaySrc));
	overlaySrc.pixelFormat = -1;
	sce_paf_memset(&config, 0, sizeof(config));
	config.overlayAlpha = -1;
	config.jpegCompressionRatio = 64;
	config.scaleX = 1.0f;
	config.scaleY = 1.0f;
	sce_paf_memset(&createIn, 0, sizeof(createIn));
	sce_paf_memset(&createOut, 0, sizeof(createOut));

	rtc::Tick localTick = 0;
	int ret = rtc::GetCurrentLocalTick(&localTick);
	bool mainLocked = false;
	bool overlayLocked = false;
	uint8_t *workMem = NULL;

	if (ret == 0) {
		m_exif.gpsData = &m_gps;
		m_exif.makerNote = &m_makerNoteCopy;
		if (PopulateExifMetadata(m_input.frameInfo, m_input.locationInfo,
					 m_input.photoMeta, localTick, &m_exif) != 0) {
			ret = CAMERA_CORE_ERROR_GENERIC;
		} else {
			Surface *mainSurf = m_input.surface.get();
			if (mainSurf != NULL) {
				mainLocked = true;
				mainSrc.pixelBuffer = mainSurf->Lock(0);
				mainSrc.width = static_cast<SceUInt32>(mainSurf->GetWidth());
				mainSrc.height = static_cast<SceUInt32>(mainSurf->GetHeight());
				mainSrc.pitchBytes = static_cast<SceUInt32>(mainSurf->GetStride());
				mainSrc.cropX = static_cast<SceUInt32>(m_frameInfoCopy.cropX);
				mainSrc.cropY = static_cast<SceUInt32>(m_frameInfoCopy.cropY);
				mainSrc.cropWidth = static_cast<SceUInt32>(m_frameInfoCopy.cropWidth);
				mainSrc.cropHeight = static_cast<SceUInt32>(m_frameInfoCopy.cropHeight);
				mainSrc.pixelFormat = static_cast<SceInt32>(mainSurf->m_format);
				mainSrc.reserved = (m_frameInfoCopy.format == 2) ? 1u : 0u;
			}

			if (mainSrc.pixelBuffer == NULL) {
				ret = CAMERA_CORE_ERROR_INVALID_ARGUMENT;
			} else {
				config.source = &mainSrc;
				Surface *ovSurf = m_overlay.surface.get();
				if (ovSurf != NULL) {
					overlayLocked = true;
					overlaySrc.pixelBuffer = ovSurf->Lock(0);
					overlaySrc.width = static_cast<SceUInt32>(ovSurf->GetWidth());
					overlaySrc.height = static_cast<SceUInt32>(ovSurf->GetHeight());
					overlaySrc.pitchBytes = static_cast<SceUInt32>(ovSurf->GetStride());
					overlaySrc.cropX = static_cast<SceUInt32>(m_overlay.offsetY);
					overlaySrc.cropY = static_cast<SceUInt32>(m_overlay.offsetX);
					overlaySrc.cropWidth = static_cast<SceUInt32>(m_overlay.width);
					overlaySrc.cropHeight = static_cast<SceUInt32>(m_overlay.height);
					overlaySrc.pixelFormat = static_cast<SceInt32>(ovSurf->m_format);
					overlaySrc.reserved = 0u;
				}
				if (overlaySrc.pixelBuffer != NULL) {
					config.overlay = &overlaySrc;
					config.overlayAlpha = static_cast<SceInt32>(m_option.overlayAlpha);
				}

				if (m_option.format == 1)
					config.outputFormat = PIC_FORMAT_BMP;
				else if (m_option.format == 2)
					config.outputFormat = PIC_FORMAT_RAW;
				else
					config.outputFormat = PIC_FORMAT_JPEG;

				config.outputFlags = (m_option.destination == 0) ? PIC_OUTPUT_FLAG_FILE : 0u;
				if (m_option.format == 0)
					config.jpegCompressionRatio = m_option.jpegCompressionRatio;

				PictureWorkSize workSz;
				workSz.outputBufferSize = 0;
				workSz.workMemorySize = 0;

				if (pictureFileCreatorGetWorkSize(&config, &workSz) != 0) {
					ret = CAMERA_CORE_ERROR_GENERIC;
				} else {
					if (m_option.destination == 1) {
						createOut.outputBuffer = m_option.outputBuffer;
						createOut.outputBufferSize = m_option.outputBufferSize;
					}
					if (workSz.outputBufferSize != 0 &&
					    workSz.outputBufferSize > createOut.outputBufferSize) {
						ret = CAMERA_CORE_ERROR_GENERIC;
					} else if (workSz.workMemorySize != 0 &&
						   (createOut.workMemorySize = workSz.workMemorySize,
						    workMem = new uint8_t[workSz.workMemorySize],
						    createOut.workMemory = workMem,
						    workMem == NULL)) {
						ret = CAMERA_CORE_ERROR_OUT_OF_MEMORY;
					} else {
						if (m_option.destination == 0) {
							createOut.outputFilePath = m_option.filePath;
							createOut.ioBufferSize = 0x10000;
						}
						createIn.config = &config;
						createIn.exif = &m_exif;
						createIn.cancelFunc = CheckEncodeJobCanceled;
						createIn.cancelUserData = this;

						int written = pictureFileCreatorCreate(&createIn, &createOut);
						if (written > 0) {
							m_encodedSize = static_cast<uint32_t>(written);
							if (workMem != NULL) {
								delete[] workMem;
								workMem = NULL;
							}
							if (m_option.destination == 0 &&
							    m_option.registerToPhotoDb) {
								uint64_t photoId = (uint64_t)-1;
								ret = ExportPhotoToDatabase(
									m_option.filePath,
									m_option.format,
									localTick,
									&photoId);
								if (ret >= 0) {
									m_outputWidth = m_frameInfoCopy.cropWidth;
									m_outputHeight = m_frameInfoCopy.cropHeight;
									m_outputOrientation = m_locationCopy.exifOrientation;
									m_photoId = photoId;
								}
							}
						} else {
							ret = (written < 0) ? written : CAMERA_CORE_ERROR_GENERIC;
						}
					}
				}
			}

			if (mainLocked && m_input.surface.get() != NULL)
				m_input.surface->Unlock();
			if (overlayLocked && m_overlay.surface.get() != NULL)
				m_overlay.surface->Unlock();
		}
	}

	m_input.surface = NULL;
	m_overlay.surface = NULL;
	if (workMem != NULL)
		delete[] workMem;
	return ret;
}
