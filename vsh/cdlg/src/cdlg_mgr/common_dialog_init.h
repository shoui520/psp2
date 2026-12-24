/*
 * common_dialog_init.h: what SceCommonDialog's callers in the system give the
 * dialogs that no SDK header has: the second argument of the two-argument
 * Inits, and the calendar review dialog's parameter and result.
 */
#ifndef COMMON_DIALOG_INIT_H
#define COMMON_DIALOG_INIT_H

#include <scetypes.h>
#include <common_dialog.h>

/* the calendar review dialog's parameter: no SDK header has it; the dialog's
   own part only its plugin reads */
typedef struct CalendarReviewDialogParam {
	SceUInt32 sdkVersion;
	SceCommonDialogParam commonParam;
	/* the .ics file */
	char fileName[1024];
	void *workMemory;
	/* the event cannot be saved */
	SceInt32 readOnly;
	SceUInt8 reserved[32];
} CalendarReviewDialogParam;

typedef struct CalendarReviewDialogResult {
	SceInt32 result;
	SceUInt8 reserved[32];
} CalendarReviewDialogResult;

/*
 * What Init2's caller gives the plugin besides the parameter, and what Init
 * gives it for an application. The names are ours: Init sets the first two
 * to 1 and clears the two after the age restriction; Init2 takes them from
 * its caller.
 */
typedef struct NetCheckDialogInitArg {
	SceUInt16 enabled[2];
	SceUInt16 useAgeRestriction;
	SceUInt16 cleared[2];
	SceUInt8 reserved[122];
} NetCheckDialogInitArg;

/* the argument of the two-argument Init (SceCommonDialog_AC20DAF9) */
typedef struct PhotoReviewDialogInitArg {
	SceUInt32 priority;
	SceUInt8 reserved[32];
} PhotoReviewDialogInitArg;

/* the argument of the two-argument Init (SceCommonDialog_FEBF87EB) */
typedef struct CameraImportDialogInitArg {
	SceUInt32 priority;
	SceUInt8 reserved[32];
} CameraImportDialogInitArg;

/* the argument of the two-argument Init (SceCommonDialog_452DA757) */
typedef struct PhotoImportDialogInitArg {
	SceUInt32 priority;
	SceUInt8 reserved[32];
} PhotoImportDialogInitArg;

#endif
