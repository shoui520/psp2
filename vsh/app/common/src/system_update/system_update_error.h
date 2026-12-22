/*
 * system_update_error.h: SystemUpdateResult -> RCO message ID & error code mapping.
 */
#ifndef _SYSTEM_UPDATE_ERROR_H
#define _SYSTEM_UPDATE_ERROR_H

#include <stdint.h>
#include <system_update/system_update_job.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

void systemUpdateGetErrorMessageId(SystemUpdateResult res, uint32_t *outMsgHash,
				   bool *outUseSystemError);
int systemUpdateSetDialogErrorCode(SystemUpdateResult res, CommonGuiMessageDialogParam *param);

#endif
