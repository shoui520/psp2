#include "be_core_player.h"
#include "be_component.h"

bool BeStreamPlayer::GetDemuxInfo(BeComponentInfo *info)
{
	if (m_demux)
		return m_demux->GetInfo(info);
	return false;
}

bool BeStreamPlayer::GetAubufInfo(BeComponentInfo *info)
{
	if (m_aubuf)
		return m_aubuf->GetInfo(info);
	return false;
}

bool BeStreamPlayer::GetAframebufInfo(BeComponentInfo *info)
{
	if (m_aframebuf)
		return m_aframebuf->GetInfo(info);
	return false;
}
