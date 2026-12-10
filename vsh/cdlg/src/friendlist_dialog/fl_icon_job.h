/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * JobGetIconInfo declaration & livespace_db AppInfo client header include.
 */
#ifndef FRIENDLIST_DIALOG_ICON_JOB_H
#define FRIENDLIST_DIALOG_ICON_JOB_H

#include "appinfo_sclient_g.h"
#include "fl_vis_common.h"

namespace fl_dlg {

/* 52B SlotJobItem querying AppInfoSClientG for title icon info (0x81027b48..0x81027d16) */
class JobGetIconInfo : public paf::common::SlotJobItem {
public:
	explicit JobGetIconInfo(const char *titleId);
	virtual ~JobGetIconInfo();

	virtual void Cancel();
	virtual int32_t Run();

	paf::string m_titleId;
	LsdbIconPtr m_iconInfo;
};
typedef char JobGetIconInfoSize[sizeof(JobGetIconInfo) == 52 ? 1 : -1];

} /* namespace fl_dlg */

#endif /* FRIENDLIST_DIALOG_ICON_JOB_H */
