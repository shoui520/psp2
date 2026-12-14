/*
 * ScePhotoExport's calls other modules make that the SDK has no header for: an export from a file
 * that gives the content's id or its path (the shell's background downloads), and the batch
 * export (the host AV content handler's photo import).
 */
#ifndef LIBSCEPHOTOEXPORT_PHOTO_EXPORT_H
#define LIBSCEPHOTOEXPORT_PHOTO_EXPORT_H

#include <scetypes.h>
#include <photo_export.h>

/* what the service answers for an item */
typedef struct PhotoExportResult {
	char path[SCE_PHOTO_EXPORT_MAX_FS_PATH];
	SceInt32 contentId[2];
} PhotoExportResult;

/*
 * an item of the batch export (ScePhotoExport_2EFB7250's input); the host AV content handler puts
 * the content id an import overwrites in duration
 */
typedef struct PhotoExportBatchItem {
	char path[SCE_PHOTO_EXPORT_MAX_FS_PATH];
	SceUInt32 version;
	const char *photoTitle;
	const char *gameTitle;
	const char *gameComment;
	SceInt32 attribute;		/* what the service gets as the item's attribute */
	SceUInt8 reserved[28];
	const void *pThumbnail;		/* the thumbnail's data, or NULL to use its path */
	SceInt32 thumbnailSize;
	const char *pThumbnailPath;
	SceInt32 unusedBeforeDuration;	/* neither the library nor its callers read it */
	SceInt32 duration[2];
} PhotoExportBatchItem;

#ifdef __cplusplus
extern "C" {
#endif

/* the batch export: up to ten items; pResults gets each one's path and content id */
SceInt32 ScePhotoExport_2EFB7250(PhotoExportBatchItem *pItems, SceUInt32 count, void *workMemory,
				 ScePhotoExportCancelFunc cancelFunc,
				 void (*progressFunc)(void *, SceInt32), void *userdata,
				 SceInt32 reserved, PhotoExportResult *pResults);
/* stops the export the service is running */
SceInt32 ScePhotoExport_16B1028E(void *workMemory);
SceInt32 ScePhotoExport_76640642(const SceChar8 *photodataPath, const ScePhotoExportParam *param,
				 SceInt32 reserved, void *workMemory,
				 ScePhotoExportCancelFunc cancelFunc, void *userdata,
				 SceInt32 *pContentId);
SceInt32 ScePhotoExport_719ACE85(const SceChar8 *photodataPath, const ScePhotoExportParam *param,
				 SceInt32 reserved, void *workMemory,
				 ScePhotoExportCancelFunc cancelFunc, void *userdata,
				 SceChar8 *exportedPath, SceInt32 exportedPathLength);

#ifdef __cplusplus
}
#endif

#endif /* LIBSCEPHOTOEXPORT_PHOTO_EXPORT_H */
