/*
 * nc_mode_base.cpp: NetCheckTaskBase and NetCheckModeBase
 * (0x810088FC..0x81008A0F, 0x8100AD3A..0x8100AD9F).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include "src/livespace_db/lsdb_keys.h"
#include "nc_common.h"

namespace nc_dlg {

/* =========================================================================
 * NetCheckTaskBase (0x8100AD3A..0x8100AD9F, vtable 0x81054008)
 * ========================================================================= */

NetCheckTaskBase::NetCheckTaskBase()
	: m_finishCb(NULL)
{
}

NetCheckTaskBase::~NetCheckTaskBase()
{
}

void NetCheckTaskBase::Start(NetCheckResultCallback *cb)
{
	m_finishCb = cb;
}

void NetCheckTaskBase::Cancel()
{
}

void NetCheckTaskBase::Complete(int result)
{
	NetCheckResultCallback *cb = m_finishCb;
	if (cb != NULL) {
		m_finishCb = NULL;
		cb->OnResult(result);
		delete cb;
	}
}

/* =========================================================================
 * NetCheckModeBase (0x810088FC..0x8100899F, vtable 0x81053FB4)
 * ========================================================================= */

NetCheckModeBase::NetCheckModeBase(int modeId)
	: NetCheckTaskBase(),
	  m_modeId(modeId),
	  m_modeResult(0)
{
}

NetCheckModeBase::~NetCheckModeBase()
{
}

void NetCheckModeBase::Start(NetCheckResultCallback *cb)
{
	NetCheckTaskBase::Start(cb);
	OnStart();
}

void NetCheckModeBase::Cancel()
{
}

void NetCheckModeBase::Complete(int result)
{
	NetCheckTaskBase::Complete(result);
}

void NetCheckModeBase::FinishWithResult(int result)
{
	m_modeResult = result;
	Complete(result);
}

} /* namespace nc_dlg */
