/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * DialogCtrlBase implementation.
 */
#include <stddef.h>
#include <scetypes.h>
#include "gcd_common.h"

namespace gcd_dlg {

DialogCtrlBase::DialogCtrlBase()
	: m_owner(NULL),
	  m_activeOwner(NULL)
{
}

DialogCtrlBase::~DialogCtrlBase()
{
}

SceInt32 DialogCtrlBase::Open(PageBase *owner)
{
	m_owner = owner;
	return OpenImpl(owner);
}

SceInt32 DialogCtrlBase::Close()
{
	m_owner = NULL;
	return CloseImpl();
}

} /* namespace gcd_dlg */
