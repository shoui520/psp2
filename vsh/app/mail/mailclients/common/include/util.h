/*
 * Common utility functions for ScePsnMail (0x81056C16..0x81058BAC).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_COMMON_UTIL_H
#define VSH_APP_MAIL_MAILCLIENTS_COMMON_UTIL_H

#include <stdint.h>
#include <std/string>
#include <std/memory>
#include <common/char_encoding.h>
#include <widget/w_button_base.h>
#include <widget/core/widget.h>
#include "common/include/mail_types.h"

namespace mail {

enum AttachmentCategory {
	ATTACH_CATEGORY_UNKNOWN  = 0,
	ATTACH_CATEGORY_EMPTY    = 1,
	ATTACH_CATEGORY_IMAGE    = 2,
	ATTACH_CATEGORY_VOICE    = 4,
	ATTACH_CATEGORY_CALENDAR = 5
};

enum AttachmentFileType {
	ATTACH_FILE_UNKNOWN = 1,
	ATTACH_FILE_JPG     = 2,
	ATTACH_FILE_GIF     = 3,
	ATTACH_FILE_PNG     = 4,
	ATTACH_FILE_BMP     = 5,
	ATTACH_FILE_TIFF    = 6,
	ATTACH_FILE_MPO     = 7,
	ATTACH_FILE_3GPP    = 8,
	ATTACH_FILE_ICS     = 10
};

class GroupInfo;

inline paf::wstring Utf8ToWString(const paf::string &utf8)
{
	paf::wstring wide;

	paf::common::Utf8ToUtf16(utf8, &wide, 0);
	return wide;
}

/* stops the glow of the button whose timer ran */
void OnButtonGlowTimer(int32_t type, paf::ui::Handler *handler, paf::ui::Event *ev, void *userData);
paf::wstring FormatDateTime(uint64_t utcTick);
paf::wstring FormatCurrentDateTime();
paf::string FormatCurrentRFC3339();
paf::wstring FormatRelativeDateTime(uint64_t utcTick, bool fullFormat);
bool IsValidOnlineId(const char *str);
paf::wstring RemoveCR(const paf::wstring &src);
int32_t GetAttachmentCategory(const paf::string &path);
int32_t GetAttachmentFileType(const paf::string &path);
paf::string GetAttachmentExtension(int32_t fileType);
int32_t CheckAttachFileSize(const paf::string &path);
int32_t CheckPhotoExportFile(const paf::string &path, bool checkFormat);
int32_t ValidateAttachFile(const paf::string &path);
int32_t LoadImageToWidget(paf::ui::Widget *widget, const paf::string &path,
			  paf::ui::HandlerCB cb, void *userData);
int32_t PlayCommonSE();
paf::string JoinPath(const char *dir, const paf::string &name);
void SetGroupIconTexture(paf::ui::Widget *widget,
			 paf::intrusive_ptr<GroupInfo> group);
void ClearGroupAvatarCaches(paf::intrusive_ptr<GroupInfo> group);
paf::intrusive_ptr<Address> CreateAddressFromString(const paf::string &onlineId);
paf::intrusive_ptr<Address> CreateAddressFromNpId(const SceNpId *npId);
void TruncateGroupMembers(paf::intrusive_ptr<GroupInfo> group, size_t maxCount);
paf::string GetAttachDirPath();
int32_t ResetAttachDir();
int32_t CalcVoiceDurationSeconds(int32_t msec);

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_COMMON_UTIL_H */
