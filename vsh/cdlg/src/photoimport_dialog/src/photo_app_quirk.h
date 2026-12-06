/*
 * ScePhotoImportDialogPlugin: application-specific SQL filter and title quirks
 * (0x81009030..0x810090FF).
 */
#ifndef PHOTOIMPORT_PHOTO_APP_QUIRK_H
#define PHOTOIMPORT_PHOTO_APP_QUIRK_H

#include <versatileparam/idparam.h>
#include <src/paf_types.h>

struct PhotoAppQuirk {
	const char *titleId;
	const char *sqlFilter;
	paf::IDParam titleMsgId;
	Locale titleLocale;
};

const PhotoAppQuirk *GetPhotoAppQuirk();

#endif /* PHOTOIMPORT_PHOTO_APP_QUIRK_H */
