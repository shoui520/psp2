/*
 * grief_report_launch.h: hands a message to SceGriefReportDialogApp through
 * grief_report.tmp in the shared grief report work directory.
 */
#ifndef GRIEF_REPORT_LAUNCH_H
#define GRIEF_REPORT_LAUNCH_H

#include "vsh/app/grief_report_dialog/grief_report_input.h"

enum GriefReportLaunchError {
	GRIEF_REPORT_ERR_INVALID_ARG = (int)0x80106671,
	GRIEF_REPORT_ERR_STATE       = (int)0x80106675,
	GRIEF_REPORT_ERR_NO_MEMORY   = (int)0x80106677,
	GRIEF_REPORT_ERR_WRITE       = (int)0x80106678
};

int griefReportLaunchGroupMessage(const GriefInputGroupMessage *data);
int griefReportLaunchInvitation(const GriefInputInvitation *data);
int griefReportLaunchGameAlert(const GriefInputGameAlert *data);

#endif /* GRIEF_REPORT_LAUNCH_H */
