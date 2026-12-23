#include "pub_file_check.h"

void CFileCheck::check(CStream *stream, int type)
{
	switch (type) {
	case FILE_TROPHY_ARCHIVE_PS3:
	case FILE_TROPHY_ARCHIVE:
	case FILE_TROPHY_ARCHIVE_PS4:
		checkTrophyArchive(stream, type);
		return;
	case FILE_TROPHY_SET_ICON:
		checkImage(stream, 320, 176, 24, 32, 0, false, true);
		return;
	case FILE_TROPHY_ICON:
		checkImage(stream, 240, 240, 24, 32, 0x32000, false, true);
		return;
	case FILE_PS3_RSX:
	case FILE_PS3_EMBEDDED:
	case FILE_PS3_MSELF_RSX:
		checkElf(stream, type);
		return;
	case FILE_PS3_EBOOT:
	case FILE_PS3_SELF:
	case FILE_PS3_MSELF:
	case FILE_PROGRAM_EBOOT:
	case FILE_PROGRAM:
	case FILE_PROGRAM_SCE_MODULE:
	case FILE_PROGRAM_RIGHT:
	case FILE_PROGRAM_EBOOT_NON_GAME:
	case FILE_PROGRAM_EBOOT_BG:
		checkSelf(stream, type);
		return;
	case FILE_PS3_EDATA:
	case FILE_PS3_SDATA:
	case FILE_PS3_SDATA + 1:
		checkNpd(stream, type);
		return;
	case FILE_IMAGE_ICON:
		checkImage(stream, 128, 128, 24, 0, 0x8000, true, false);
		return;
	case FILE_IMAGE_SPLASH:
		checkImage(stream, 960, 544, 24, 0, 0x96000, true, false);
		return;
	case FILE_IMAGE_MANUAL:
		checkManualImage(stream);
		return;
	case FILE_TITLE_DATA:
		checkTitleData(stream);
		return;
	case FILE_LIVE_AREA_TEMPLATE:
		checkLiveAreaTemplate(stream, false);
		return;
	case FILE_LIVE_AREA_IMAGE:
		checkLiveAreaImage(stream);
		return;
	case FILE_CHANGE_INFO:
		checkChangeInfo(stream);
		return;
	case FILE_LIVE_AREA_TEMPLATE_PATCH:
		checkLiveAreaTemplate(stream, true);
		return;
	case FILE_THEME_PREVIEW:
	case FILE_THEME_BACKGROUND:
		checkImage(stream, 960, 512, 24, 0, 0x96000, true, false);
		return;
	case FILE_THEME_HOME_PREVIEW:
	case FILE_THEME_START_PREVIEW:
		checkImage(stream, 480, 272, 24, 0, 0x20800, true, false);
		return;
	case FILE_THEME_PACKAGE:
		checkImage(stream, 226, 128, 24, 0, 0xc000, true, false);
		return;
	case FILE_THEME_THUMBNAIL:
		checkImage(stream, 360, 192, 32, 0, 0x43c00, false, false);
		return;
	case FILE_THEME_ICON:
		checkImage(stream, 128, 128, 24, 0, 0x8000, true, false);
		return;
	case FILE_THEME_PAGE:
		checkImage(stream, 22, 22, 24, 0, 0x1000, true, false);
		return;
	case FILE_THEME_NOTICE:
		checkImage(stream, 120, 110, 24, 0, 0x3000, true, false);
		return;
	case FILE_KEYSTONE:
		checkSize(stream, 96, false);
		return;
	case FILE_CLEARSIGN:
		checkSize(stream, 512, false);
		return;
	case FILE_PACKAGE:
	case FILE_PACKAGE_HEAD:
		checkPackage(stream, type);
		return;
	}
	if (type >= FILE_PARAM_PS3_DISC && type <= FILE_PARAM_PS3_END)
		checkPs3Param(stream, type);
	else if (type >= FILE_PARAM && type <= FILE_PARAM_END)
		checkParam(stream, type);
	else
		m_log->put(CHECK_LOG_ERROR, "%s: Unsupported File Type(%x).",
			   stream->m_state.m_name, (uint32_t)type, 0);
}

void CFileCheck::Check(CCheckLog *log, CCheckAbort *abort, CheckContext *context,
		       CTempStorage *storage, CStream *stream, int type)
{
	CFileCheck check(log, abort, context, storage);

	check.check(stream, type);
}
