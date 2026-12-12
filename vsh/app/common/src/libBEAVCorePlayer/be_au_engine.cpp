#include "be_core_player.h"
#include "be_component.h"

bool BeAuEngine::GetAubufInfo(int index, BeComponentInfo *info)
{
	if (index == 0 && m_audio && m_audio->aubuf)
		return m_audio->aubuf->GetInfo(info);
	if (index == 1 && m_video && m_video->aubuf)
		return m_video->aubuf->GetInfo(info);
	return false;
}

bool BeAuEngine::GetVframebufInfo(BeComponentInfo *info)
{
	if (m_video && m_video->framebuf)
		return m_video->framebuf->GetInfo(info);
	return false;
}

bool BeAuEngine::GetAframebufInfo(BeComponentInfo *info)
{
	if (m_audio && m_audio->framebuf)
		return m_audio->framebuf->GetInfo(info);
	return false;
}
