/*
 * nc_mode_error.cpp: NetCheckErrorMode (0x81004B4C..0x81004CC7).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "src/livespace_db/lsdb_keys.h"
#include "nc_common.h"

using namespace paf;

namespace nc_dlg {

NetCheckErrorMode::NetCheckErrorMode()
	: NetCheckModeBase(0),
	  m_errorCode(0)
{
}

void NetCheckErrorMode::Start(NetCheckResultCallback *cb)
{
	g_ctrl->GetResult(&m_errorCode);
	if (m_errorCode != 0)
		NetCheckModeBase::Start(cb);
	else
		FinishWithResult(0);
}

void NetCheckErrorMode::Cancel()
{
}

void NetCheckErrorMode::OnStart()
{
	IDParam titleId("", NC_MSG_DEFAULT_ERROR);
	ErrorDialogHandler *handler = new ErrorDialogHandler(this);
	GuiOpenErrorDialog(titleId, m_errorCode, handler, 0);
}

void NetCheckErrorMode::ErrorDialogHandler::operator()(SceInt32 value, SceInt32 button)
{
	(void)button;
	GuiCloseDialog(value);
	m_owner->FinishWithResult(0);
}

} /* namespace nc_dlg */
