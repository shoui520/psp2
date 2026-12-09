/*
 * DialogCtrlBase implementation for SceNpMessageDlgImplPlugin.
 */
#include <stddef.h>
#include <scetypes.h>
#include "psm_proxy_common.h"

namespace psm_proxy {

DialogCtrlBase::DialogCtrlBase()
	: m_owner(NULL), m_activeOwner(NULL)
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
	SceInt32 ret = CloseImpl();
	m_owner = NULL;
	return ret;
}

} /* namespace psm_proxy */
