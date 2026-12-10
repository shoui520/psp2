/*
 * The player's wrapper of SceBemp2sys's stream information handle. Each query sends the
 * handle one control message; a query fails when there is no handle or the library refuses it.
 */
#include "be_stream_info.h"

BeStreamInfo::BeStreamInfo()
{
	m_handle = 0;
}

bool BeStreamInfo::Terminate()
{
	if (m_handle != 0) {
		SceBemp2sys_6D48B143(m_handle);
		SceBemp2sys_C877BD9E(m_handle);
		m_handle = 0;
	}
	return true;
}

BeStreamInfo::~BeStreamInfo()
{
	Terminate();
}

bool BeStreamInfo::Initialize()
{
	BeMp2sysStreamInfoInitParam param;

	if (m_handle != 0)
		return false;
	if (SceBemp2sys_81EB635C(&m_handle) != 0 || m_handle == 0)
		return false;
	param.sink = this;
	return SceBemp2sys_958E24CE(m_handle, &param) == 0;
}

void BeStreamInfo::OnPesHeader(uint16_t pid, BeMp2sysTime pts, BeMp2sysTime dts)
{
}

void BeStreamInfo::OnPesPayload(uint16_t pid, BeMp2sysTime pts, BeMp2sysTime dts, const uint8_t *data,
	int32_t size)
{
}

void BeStreamInfo::OnSection(uint16_t pid, const uint8_t *section, int32_t length, int32_t status,
	BeMp2sysSectionStorage *storage)
{
}

void BeStreamInfo::OnTsPayload(BeMp2sysPidInfo *pidInfo, const uint8_t *data, int32_t size)
{
}

void BeStreamInfo::OnTsPacket(BeMp2sysPidInfo *pidInfo, const uint8_t *packet, int32_t packetSize,
	const uint8_t *payload, int32_t payloadSize)
{
}

bool BeStreamInfo::IsPatComplete()
{
	int complete;

	if (m_handle == 0)
		return false;
	complete = 0;
	if (SceBemp2sys_25E3FEF3(m_handle, BE_MP2SYS_STREAM_INFO_IS_PAT_COMPLETE, &complete) != 0)
		return false;
	return complete != 0;
}

int BeStreamInfo::GetProgramCount()
{
	int count;

	if (m_handle == 0)
		return 0;
	count = 0;
	if (SceBemp2sys_25E3FEF3(m_handle, BE_MP2SYS_STREAM_INFO_GET_PROGRAM_COUNT, &count) != 0)
		return 0;
	return count;
}

int BeStreamInfo::GetProgramList(int maxCount, uint16_t *programs)
{
	BeMp2sysProgramListParam param;

	if (m_handle == 0)
		return 0;
	param.maxCount = maxCount;
	param.programs = programs;
	if (SceBemp2sys_25E3FEF3(m_handle, BE_MP2SYS_STREAM_INFO_GET_PROGRAM_LIST, &param) != 0)
		return 0;
	return param.count;
}

bool BeStreamInfo::GetPmtPid(uint16_t programNumber, uint16_t *pmtPid)
{
	BeMp2sysProgramPidParam param;

	if (m_handle == 0)
		return false;
	param.key = programNumber;
	if (SceBemp2sys_25E3FEF3(m_handle, BE_MP2SYS_STREAM_INFO_GET_PMT_PID, &param) != 0)
		return false;
	*pmtPid = param.value;
	return param.found != 0;
}

bool BeStreamInfo::IsPmtComplete(uint16_t pmtPid)
{
	BeMp2sysPmtParam param;

	if (m_handle == 0)
		return false;
	param.pmtPid = pmtPid;
	if (SceBemp2sys_25E3FEF3(m_handle, BE_MP2SYS_STREAM_INFO_IS_PMT_COMPLETE, &param) != 0)
		return false;
	return param.result != 0;
}

bool BeStreamInfo::GetProgramNumber(uint16_t pmtPid, uint16_t *programNumber)
{
	BeMp2sysProgramPidParam param;

	if (m_handle == 0)
		return false;
	param.key = pmtPid;
	if (SceBemp2sys_25E3FEF3(m_handle, BE_MP2SYS_STREAM_INFO_GET_PROGRAM_NUMBER, &param) != 0)
		return false;
	*programNumber = param.value;
	return param.found != 0;
}

int BeStreamInfo::GetEsCount(uint16_t pmtPid)
{
	BeMp2sysPmtParam param;

	if (m_handle == 0)
		return 0;
	param.pmtPid = pmtPid;
	if (SceBemp2sys_25E3FEF3(m_handle, BE_MP2SYS_STREAM_INFO_GET_ES_COUNT, &param) != 0)
		return 0;
	return param.result;
}

int BeStreamInfo::GetEsList(uint16_t pmtPid, int maxCount, BeMp2sysEsEntry *entries)
{
	BeMp2sysEsListParam param;

	if (m_handle == 0)
		return 0;
	param.pmtPid = pmtPid;
	param.maxCount = maxCount;
	param.entries = entries;
	if (SceBemp2sys_25E3FEF3(m_handle, BE_MP2SYS_STREAM_INFO_GET_ES_LIST, &param) != 0)
		return 0;
	return param.count;
}

bool BeStreamInfo::GetEsAvStreamType(uint16_t pmtPid, uint16_t esPid, int *avStreamType)
{
	BeMp2sysEsAvStreamTypeParam param;

	if (m_handle == 0)
		return false;
	param.pmtPid = pmtPid;
	param.esPid = esPid;
	if (SceBemp2sys_25E3FEF3(m_handle, BE_MP2SYS_STREAM_INFO_GET_ES_AV_STREAM_TYPE, &param) != 0)
		return false;
	*avStreamType = param.avStreamType;
	return param.found != 0;
}

const uint8_t *BeStreamInfo::GetPidDescriptors(uint16_t pmtPid, uint16_t pid, int *length)
{
	BeMp2sysPidDescriptorsParam param;

	if (m_handle == 0)
		return 0;
	param.pmtPid = pmtPid;
	param.pid = pid;
	if (SceBemp2sys_25E3FEF3(m_handle, BE_MP2SYS_STREAM_INFO_GET_PID_DESCRIPTORS, &param) != 0)
		return 0;
	*length = param.length;
	return param.descriptors;
}

bool BeStreamInfo::SetPidFilter(uint16_t pid, uint32_t mask, void *listener)
{
	BeMp2sysPidFilterParam param;

	if (m_handle == 0)
		return false;
	param.pid = pid;
	param.mask = mask;
	param.listener = listener;
	if (SceBemp2sys_25E3FEF3(m_handle, BE_MP2SYS_STREAM_INFO_SET_PID_FILTER, &param) != 0)
		return false;
	return param.result != 0;
}

bool BeStreamInfo::AddPidFilterMask(uint16_t pid, uint32_t mask)
{
	BeMp2sysPidFilterMaskParam param;

	if (m_handle == 0)
		return false;
	param.pid = pid;
	param.mask = mask;
	if (SceBemp2sys_25E3FEF3(m_handle, BE_MP2SYS_STREAM_INFO_ADD_PID_FILTER_MASK, &param) != 0)
		return false;
	return param.result != 0;
}

bool BeStreamInfo::RemovePidFilterMask(uint16_t pid, uint32_t mask)
{
	BeMp2sysPidFilterMaskParam param;

	if (m_handle == 0)
		return false;
	param.pid = pid;
	param.mask = mask;
	if (SceBemp2sys_25E3FEF3(m_handle, BE_MP2SYS_STREAM_INFO_REMOVE_PID_FILTER_MASK, &param) != 0)
		return false;
	return param.result != 0;
}

bool BeStreamInfo::RemovePidFilter(uint16_t pid)
{
	BeMp2sysPidParam param;

	if (m_handle == 0)
		return false;
	param.pid = pid;
	if (SceBemp2sys_25E3FEF3(m_handle, BE_MP2SYS_STREAM_INFO_REMOVE_PID_FILTER, &param) != 0)
		return false;
	return param.result != 0;
}
