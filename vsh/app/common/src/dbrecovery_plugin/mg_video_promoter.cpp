/*
 * The promoter of the MagicGate videos: the handle its users hold.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include "mg_video_promoter.h"

MgVideoPromoter::MgVideoPromoter() : m_impl(NULL)
{
}

MgVideoPromoter::~MgVideoPromoter()
{
	delete m_impl;
}

int MgVideoPromoter::Init(MgVideoPromoterParam param, int flags)
{
	m_impl = new MgVideoPromoterImpl();
	if (m_impl == NULL)
		return 2;
	return m_impl->Init(param);
}

int MgVideoPromoter::Execute(int flags)
{
	if (m_impl == NULL)
		return 4;

	int err = m_impl->Execute();

	if (err == 0) {
		m_impl->Unmount();
		return 0;
	}
	return err;
}

int MgVideoPromoter::GetTotalCount(uint32_t *outCount)
{
	m_impl->GetTotalCount(outCount);
	m_impl->Unmount();
	return 0;
}
