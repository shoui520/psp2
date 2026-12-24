/*
 * picture_file_creator.h: ScePictureFileCreator interface (JPEG/BMP picture
 * encoding with EXIF 2.21 APP1 metadata and Sony MakerNote). Built into
 * SceShell (3.650.011-CEX: 0x81365BFC - 0x8136695F) and ScePsnMail.
 */
#ifndef SHELL_PICTURE_FILE_CREATOR_H
#define SHELL_PICTURE_FILE_CREATOR_H

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <rtc/rtc.h>

struct PictureExifRational {
	SceUInt32 numerator;
	SceUInt32 denominator;
};

struct PictureMakerNoteGeoPair {
	SceInt32 first;
	SceInt32 second;
};

template <typename ValueType>
struct PictureExifField {
	ValueType value;
	bool present;

	PictureExifField() : present(false) {}

	PictureExifField &operator=(const PictureExifField &other)
	{
		if (this != &other) {
			value = other.value;
			present = other.present;
		}
		return *this;
	}

	void Set(const ValueType &newValue)
	{
		value = newValue;
		present = true;
	}

	void Clear()
	{
		present = false;
	}
};

struct PictureMakerNote {
	PictureExifField<paf::string> formatVersion;		/* PEFV: "1.0" */
	PictureExifField<paf::string> gameContentId;		/* GCID */
	PictureExifField<paf::string> gameProductName;		/* GPNM */
	PictureExifField<paf::string> gameDescription;		/* GDSC */
	PictureExifField<paf::string> albumTitle;		/* ALBM */
	PictureExifField<paf::string> photoSourceInfo;		/* PSIS */
	PictureExifField<paf::string> photoType;		/* PTYP */
	PictureExifField<PictureMakerNoteGeoPair> locationAccuracy;	/* LLAC */
	PictureExifField<PictureMakerNoteGeoPair> panHorizontalRate;	/* PHFR */
	PictureExifField<PictureMakerNoteGeoPair> panVerticalRate;	/* PVFR */
	PictureExifField<PictureMakerNoteGeoPair> panYawPitchRoll;	/* PYPR */
};

struct PictureExifData {
	PictureExifField<SceUInt16> compression;		/* Tag 259 (0x0103) */
	PictureExifField<paf::string> make;			/* Tag 271 (0x010F) */
	PictureExifField<paf::string> model;			/* Tag 272 (0x0110) */
	PictureExifField<SceUInt16> orientation;		/* Tag 274 (0x0112) */
	PictureExifField<PictureExifRational> xResolution;	/* Tag 282 (0x011A) */
	PictureExifField<PictureExifRational> yResolution;	/* Tag 283 (0x011B) */
	PictureExifField<SceUInt16> resolutionUnit;		/* Tag 296 (0x0128) */
	PictureExifField<paf::string> software;			/* Tag 305 (0x0131) */
	PictureExifField<paf::string> dateTime;			/* Tag 306 (0x0132) */
	PictureExifField<SceUInt16> yCbCrPositioning;		/* Tag 531 (0x0213) */
	PictureExifField<char[4]> exifVersion;			/* Tag 36864 (0x9000) */
	PictureExifField<paf::string> dateTimeOriginal;		/* Tag 36867 (0x9003) */
	PictureExifField<paf::string> dateTimeDigitized;	/* Tag 36868 (0x9004) */
	PictureExifField<SceUInt8[4]> componentsConfiguration;	/* Tag 37121 (0x9101) */
	PictureExifField<SceUInt16> flash;			/* Tag 37385 (0x9209) */
	PictureExifField<char[4]> flashpixVersion;		/* Tag 40960 (0xA000) */
	PictureExifField<SceUInt16> colorSpace;			/* Tag 40961 (0xA001) */
	PictureExifField<SceUInt32> pixelXDimension;		/* Tag 40962 (0xA002) */
	PictureExifField<SceUInt32> pixelYDimension;		/* Tag 40963 (0xA003) */
	PictureExifField<SceUInt16> customRendered;		/* Tag 41985 (0xA401) */
	PictureExifField<SceUInt16> exposureMode;		/* Tag 41986 (0xA402) */
	PictureExifField<SceUInt16> whiteBalance;		/* Tag 41987 (0xA403) */
	PictureExifField<SceUInt16> sceneCaptureType;		/* Tag 41990 (0xA406) */
	PictureExifField<paf::string> interopIndex;		/* Tag 1 (0x0001) */
	PictureExifField<char[4]> interopVersion;		/* Tag 2 (0x0002) */
	PictureMakerNote *makerNote;
	void *gpsData;
};

struct PictureSourceInfo {
	void *pixelBuffer;
	SceUInt32 width;
	SceUInt32 height;
	SceUInt32 pitchBytes;
	SceUInt32 cropX;
	SceUInt32 cropY;
	SceUInt32 cropWidth;
	SceUInt32 cropHeight;
	SceInt32 pixelFormat;
	SceUInt32 reserved;

	PictureSourceInfo()
		: pixelBuffer(NULL), width(0), height(0), pitchBytes(0), cropX(0), cropY(0),
		  cropWidth(0), cropHeight(0), pixelFormat(-1), reserved(0) {}
};

struct PictureEncodeConfig {
	const PictureSourceInfo *source;
	const PictureSourceInfo *overlay;
	SceInt32 outputFormat;		/* 0 = JPEG, 1 = BMP, 2 = RAW */
	SceUInt32 outputFlags;		/* bit 0 = file output, bit 1 = external thumb temp file */
	SceUInt8 overlayAlpha;
	SceUInt8 jpegCompressionRatio;
	SceUInt8 padBytes[2];
	float scaleX;
	float scaleY;

	PictureEncodeConfig()
		: source(NULL), overlay(NULL), outputFormat(0), outputFlags(0), overlayAlpha(0xFF),
		  jpegCompressionRatio(64), scaleX(1.0f), scaleY(1.0f) {}
};

struct PictureWorkSize {
	SceSize outputBufferSize;
	SceSize workMemorySize;

	PictureWorkSize() : outputBufferSize(0), workMemorySize(0) {}
};

struct PictureCreateInput {
	const PictureEncodeConfig *config;
	const PictureExifData *exif;
	int (*cancelFunc)(void *);
	void *cancelUserData;

	PictureCreateInput() : config(NULL), exif(NULL), cancelFunc(NULL), cancelUserData(NULL) {}
};

struct PictureCreateOutput {
	void *outputBuffer;
	SceSize outputBufferSize;
	void *workMemory;
	SceSize workMemorySize;
	const char *outputFilePath;
	SceUInt32 ioBufferSize;
	const char *thumbTempPath;
	SceUInt32 thumbIoBufferSize;

	PictureCreateOutput()
		: outputBuffer(NULL), outputBufferSize(0), workMemory(NULL), workMemorySize(0),
		  outputFilePath(NULL), ioBufferSize(0), thumbTempPath(NULL), thumbIoBufferSize(0) {}
};

int pictureFileCreatorInit(void);				/* 0x81365BFC */
int pictureFileCreatorGetWorkSize(const PictureEncodeConfig *config,
				  PictureWorkSize *outSize);	/* 0x81366060 */
int pictureFileCreatorCreate(const PictureCreateInput *input,
			     PictureCreateOutput *output);	/* 0x8136638A */
int pictureExifInitDefaults(PictureExifData *exif);		/* 0x81366678 */
int pictureMakerNoteInit(PictureMakerNote *makerNote);		/* 0x813667FC */
int pictureExifSetDateTime(PictureExifData *exif,
			   paf::rtc::Tick tick);		/* 0x81366876 */

#endif /* SHELL_PICTURE_FILE_CREATOR_H */
