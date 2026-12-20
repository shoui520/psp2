#pragma once

#include <message_dialog.h>

int wpMsgDialogShowSystemMsg(SceMsgDialogSystemMessageType sysMsgType, SceInt32 value);
int wpCommonDialogQueueUpdate(void);
int wpCommonDialogUpdateCallback(void);
