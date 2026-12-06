/*
 * SceCamImportDialogPlugin: ScePictureFileCreator integration, EXIF/GPS helpers,
 * and ScePhotoExport registration.
 */
#ifndef CAMERAIMPORT_DIALOG_PICTURE_FILE_CREATOR_H
#define CAMERAIMPORT_DIALOG_PICTURE_FILE_CREATOR_H

#include <stdint.h>
#include <scetypes.h>

class ImageEncodeJobItem;
struct PhotoExportManager;

/* Global ScePictureFileCreator & PhotoExport lifecycle */
int PictureFileCreatorTerm(void);

int PhotoExportInit(void);
void PhotoExportTerm(void);
PhotoExportManager *PhotoExportGetInstance(void);
int PhotoExportRegisterFile(PhotoExportManager *mgr, const char *filePath, uint64_t *outPhotoId);

#endif /* CAMERAIMPORT_DIALOG_PICTURE_FILE_CREATOR_H */
