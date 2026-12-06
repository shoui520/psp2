/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * legacy friend list common dialog plugin.
 */
#ifndef FRIENDLIST_DIALOG_PLUGIN_H
#define FRIENDLIST_DIALOG_PLUGIN_H

#include <scetypes.h>
#include <common_dialog.h>
#include <np/np_common.h>
#include <np_friendlist_dialog.h>
#include <plugin.h>
#include <widget/w_scene.h>
#include "../cdlg_mgr/common_dialog_mgr.h"
#include "../cdlg_main/common_dialog_main.h"

struct CommonDialogFriendListParam {
	SceNpFriendListDialogParam param;
	SceNpFriendListDialogResult result;
	SceCommonDialogColor bgColor;
	char apiName[64];
};
typedef char CommonDialogFriendListParamSize[sizeof(CommonDialogFriendListParam) == 256 ? 1 : -1];

#endif /* FRIENDLIST_DIALOG_PLUGIN_H */
