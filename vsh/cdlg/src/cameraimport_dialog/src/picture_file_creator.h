/*
 * SceCamImportDialogPlugin: ScePictureFileCreator (JPEG/BMP/RAW image encoder,
 * EXIF/GPS/MakerNote writer, overlay alpha-blending, and photo0 export).
 */
#ifndef CAMERAIMPORT_DIALOG_PICTURE_FILE_CREATOR_H
#define CAMERAIMPORT_DIALOG_PICTURE_FILE_CREATOR_H

#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/string.h>
#include <include/rtc/rtc.h>

class ImageEncodeJobItem;
struct CameraFrameInfo;
struct CameraLocationInfo;
struct CameraPhotoMeta;
struct CameraMakerNoteParam;

/* ScePictureFileCreator error codes */
#define PIC_CREATOR_ERROR_CANCELED		((int)0x80103001)
#define PIC_CREATOR_ERROR_INVALID_ARGUMENT	((int)0x80103002)
#define PIC_CREATOR_ERROR_OUT_OF_MEMORY		((int)0x80103003)
#define PIC_CREATOR_ERROR_IO_ERROR		((int)0x80103004)
#define PIC_CREATOR_ERROR_GENERIC		((int)0x80103005)
#define PIC_CREATOR_ERROR_INVALID_STATE		((int)0x80103006)

/* Image output formats */
enum {
	PIC_FORMAT_JPEG = 0,
	PIC_FORMAT_BMP = 1,
	PIC_FORMAT_RAW = 2
};

/* EXIF metadata model */
struct ExifRational {
	uint32_t num;
	uint32_t den;
};

struct ExifGpsMetadata {
	ExifGpsMetadata()
		: hasVersion(false), hasLatRef(false), hasLat(false), hasLonRef(false),
		  hasLon(false), altRef(0), hasAltRef(false), hasAlt(false), hasTimeStamp(false),
		  hasMeasureMode(false), hasImgDirectionRef(false), hasImgDirection(false),
		  hasMapDatum(false), hasDateStamp(false)
	{
		sce_paf_memset(version, 0, sizeof(version));
		sce_paf_memset(lat, 0, sizeof(lat));
		sce_paf_memset(lon, 0, sizeof(lon));
		alt.num = 0;
		alt.den = 1;
		sce_paf_memset(timeStamp, 0, sizeof(timeStamp));
		imgDirection.num = 0;
		imgDirection.den = 1;
	}

	uint8_t version[4];
	bool hasVersion;
	paf::string latRef;
	bool hasLatRef;
	ExifRational lat[3];
	bool hasLat;
	paf::string lonRef;
	bool hasLonRef;
	ExifRational lon[3];
	bool hasLon;
	uint8_t altRef;
	bool hasAltRef;
	ExifRational alt;
	bool hasAlt;
	ExifRational timeStamp[3];
	bool hasTimeStamp;
	paf::string measureMode;
	bool hasMeasureMode;
	paf::string imgDirectionRef;
	bool hasImgDirectionRef;
	ExifRational imgDirection;
	bool hasImgDirection;
	paf::string mapDatum;
	bool hasMapDatum;
	paf::string dateStamp;
	bool hasDateStamp;
};

struct ExifMetadata {
	ExifMetadata()
		: compression(6), hasCompression(true), hasMake(false), hasModel(false),
		  orientation(1), hasOrientation(false), hasXRes(true), hasYRes(true),
		  resUnit(2), hasResUnit(true), hasSoftware(false), hasDateTime(false),
		  yCbCrPositioning(1), hasYCbCrPositioning(true), hasExifVersion(true),
		  hasDateTimeOriginal(false), hasDateTimeDigitized(false), hasComponentsConfig(true),
		  flash(32), hasFlash(true), hasFlashpixVersion(true), colorSpace(1),
		  hasColorSpace(true), pixelXDim(0), hasPixelXDim(false), pixelYDim(0),
		  hasPixelYDim(false), customRendered(0), hasCustomRendered(true), exposureMode(0),
		  hasExposureMode(true), whiteBalance(0), hasWhiteBalance(true),
		  sceneCaptureType(0), hasSceneCaptureType(true), interopIndex("R98"),
		  hasInteropIndex(true), hasInteropVersion(true), makerNote(NULL), gps(NULL)
	{
		xRes.num = 72;
		xRes.den = 1;
		yRes.num = 72;
		yRes.den = 1;
		sce_paf_memcpy(exifVersion, "0221", 4);
		componentsConfig[0] = 1;
		componentsConfig[1] = 2;
		componentsConfig[2] = 3;
		componentsConfig[3] = 0;
		sce_paf_memcpy(flashpixVersion, "0100", 4);
		sce_paf_memcpy(interopVersion, "0100", 4);
	}

	uint16_t compression;
	bool hasCompression;
	paf::string make;
	bool hasMake;
	paf::string model;
	bool hasModel;
	uint16_t orientation;
	bool hasOrientation;
	ExifRational xRes;
	bool hasXRes;
	ExifRational yRes;
	bool hasYRes;
	uint16_t resUnit;
	bool hasResUnit;
	paf::string software;
	bool hasSoftware;
	paf::string dateTime;
	bool hasDateTime;
	uint16_t yCbCrPositioning;
	bool hasYCbCrPositioning;
	uint8_t exifVersion[4];
	bool hasExifVersion;
	paf::string dateTimeOriginal;
	bool hasDateTimeOriginal;
	paf::string dateTimeDigitized;
	bool hasDateTimeDigitized;
	uint8_t componentsConfig[4];
	bool hasComponentsConfig;
	uint16_t flash;
	bool hasFlash;
	uint8_t flashpixVersion[4];
	bool hasFlashpixVersion;
	uint16_t colorSpace;
	bool hasColorSpace;
	uint32_t pixelXDim;
	bool hasPixelXDim;
	uint32_t pixelYDim;
	bool hasPixelYDim;
	uint16_t customRendered;
	bool hasCustomRendered;
	uint16_t exposureMode;
	bool hasExposureMode;
	uint16_t whiteBalance;
	bool hasWhiteBalance;
	uint16_t sceneCaptureType;
	bool hasSceneCaptureType;
	paf::string interopIndex;
	bool hasInteropIndex;
	uint8_t interopVersion[4];
	bool hasInteropVersion;
	CameraMakerNoteParam *makerNote;
	ExifGpsMetadata *gps;
};

/* Raw image surface descriptor */
struct RawImagePlane {
	const uint8_t *pixels;
	uint32_t width;
	uint32_t height;
	uint32_t pitch;
	uint32_t cropX;
	uint32_t cropY;
	uint32_t cropW;
	uint32_t cropH;
	int pixelFormat;
	int yuvStandard;
};

/* Encoding configuration passed to QueryWorkMemorySize / CreatePictureFile */
struct PictureEncodeConfig {
	const RawImagePlane *baseImage;
	const RawImagePlane *overlayImage;
	int format;
	uint32_t destFlags;
	uint8_t overlayAlpha;
	uint8_t jpegCompressionRatio;
	float scaleX;
	float scaleY;
};

struct PictureEncodeRequest {
	const PictureEncodeConfig *config;
	const ExifMetadata *exif;
	int (*isCanceled)(void *arg);
	void *cancelArg;
};

struct PictureOutputTarget {
	void *outputBuffer;
	uint32_t outputBufferSize;
	void *workMemory;
	uint32_t workMemorySize;
	const char *filePath;
	uint32_t fileOpenFlags;
	const char *thumbTempPath;
	uint32_t thumbOpenFlags;
};

struct PictureMemoryRequirement {
	uint32_t outputBufferSize;
	uint32_t workMemorySize;
};

/* Global ScePictureFileCreator & PhotoExport lifecycle */
int PictureFileCreatorInit(void);
int PictureFileCreatorTerm(void);
int BuildExifMetadata(const CameraFrameInfo *frameInfo, const CameraLocationInfo *location,
		      const CameraPhotoMeta *meta, paf::rtc::Tick localTick, ExifMetadata *exif);
int QueryWorkMemorySize(const PictureEncodeConfig *config, PictureMemoryRequirement *outReq);
int CreatePictureFile(const PictureEncodeRequest *req, const PictureOutputTarget *target);
int ExportPhotoToDatabase(const char *srcPath, int format, paf::rtc::Tick localTick,
			  uint64_t *outPhotoId);

int PhotoExportInit(void);
int PhotoExportTerm(void);
int PhotoExportRegisterFile(const char *filePath, uint64_t *outPhotoId);

#endif /* CAMERAIMPORT_DIALOG_PICTURE_FILE_CREATOR_H */
