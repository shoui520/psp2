/*
 * The player's wrapper of SceBemp2sys's transport stream demultiplexer: see be_ts_demuxer.h.
 */
#include <stdint.h>
#include <scetypes.h>
#include "be_ts_demuxer.h"

void BeTsDemuxer::SetAllocator(BeAllocFunc allocFunc, BeMemalignFunc memalignFunc, BeFreeFunc freeFunc)
{
	SceBemp2sys_491AD648(allocFunc, memalignFunc, freeFunc);
}

void BeTsDemuxer::SetLogFunc(BeMp2sysLogFunc logFunc)
{
	SceBemp2sys_0287CA06(logFunc);
}

int BeTsDemuxer::SetLogLevel(int level)
{
	return SceBemp2sys_69F282FF(level);
}

int BeTsDemuxer::GetLogLevel()
{
	return SceBemp2sys_CF2FD310();
}

BeTsDemuxer::BeTsDemuxer()
{
	m_handle = 0;
}

void BeTsDemuxer::Terminate()
{
	if (m_handle != 0) {
		SceBemp2sys_D8F3128B(m_handle);
		SceBemp2sys_9EA526F4(m_handle);
		m_handle = 0;
	}
}

BeTsDemuxer::~BeTsDemuxer()
{
	Terminate();
}

bool BeTsDemuxer::Initialize(const BeTsDemuxerParam *param)
{
	BeMp2sysDemuxerInitParam init;
	bool result;

	if (m_handle != 0 || param->version != BE_TS_DEMUXER_PARAM_VERSION)
		return false;
	if (SceBemp2sys_BBB64B8E(&m_handle) != 0 || m_handle == 0)
		return false;
	init.host = this;
	init.userData = param->userData;
	init.listener = param->listener;
	init.initialBlocks = param->initialBlocks;
	init.growBlocks = param->growBlocks;
	init.maxFreeBlocks = param->maxFreeBlocks;
	init.extraHeaderSize = param->extraHeaderSize;
	init.extraHeaderBeforeSync = param->extraHeaderBeforeSync;
	init.streamInfo = param->streamInfo;
	result = false;
	if (SceBemp2sys_4EE90DC7(m_handle, &init) == 0)
		result = true;
	return result;
}

bool BeTsDemuxer::IsInitialized()
{
	return m_handle != 0;
}

BeMp2sysPidInfo *BeTsDemuxer::GetCurrentPidInfo()
{
	BeMp2sysPidInfo *pidInfo;

	if (m_handle == 0)
		return 0;
	pidInfo = 0;
	if (SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_GET_CURRENT_PID_INFO, &pidInfo) != 0)
		return 0;
	return pidInfo;
}

int BeTsDemuxer::Parse(const uint8_t *data, int size, int *consumed, SceUInt64 timeStamp)
{
	if (m_handle == 0)
		return BE_MP2SYS_ERROR_INVALID_ARG;
	return SceBemp2sys_6901B91F(m_handle, data, size, consumed, timeStamp);
}

BeMp2sysPidInfo *BeTsDemuxer::FindPidInfo(uint16_t pid)
{
	BeMp2sysFindPidInfoParam param;

	if (m_handle == 0)
		return 0;
	param.pid = pid;
	param.pidInfo = 0;
	if (SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_FIND_PID_INFO, &param) != 0)
		return 0;
	return param.pidInfo;
}

BeMp2sysPidInfo *BeTsDemuxer::GetNextProgram(BeMp2sysPidInfo *pat, BeMp2sysPidInfo *current, bool *found)
{
	BeMp2sysNextProgramParam param;

	*found = false;
	if (m_handle == 0)
		return 0;
	param.pat = pat;
	param.current = current;
	param.found = 0;
	param.next = 0;
	if (SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_GET_NEXT_PROGRAM, &param) != 0)
		return 0;
	*found = param.found != 0;
	return param.next;
}

BeMp2sysPidInfo *BeTsDemuxer::FindProgram(int programNumber)
{
	BeMp2sysFindProgramParam param;

	if (m_handle == 0)
		return 0;
	param.programNumber = programNumber;
	param.pidInfo = 0;
	if (SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_FIND_PROGRAM, &param) != 0)
		return 0;
	return param.pidInfo;
}

BeMp2sysPidInfo *BeTsDemuxer::FindNextEs(BeMp2sysPidInfo *pmt, BeMp2sysPidInfo *current, int avStreamType)
{
	BeMp2sysFindNextEsParam param;

	if (m_handle == 0)
		return 0;
	param.pmt = pmt;
	param.current = current;
	param.avStreamType = avStreamType;
	param.es = 0;
	if (SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_FIND_NEXT_ES, &param) != 0)
		return 0;
	return param.es;
}

BeMp2sysPidInfo *BeTsDemuxer::FindFirstEs(BeMp2sysPidInfo *pmt, int avStreamType)
{
	BeMp2sysFindFirstEsParam param;

	if (m_handle == 0)
		return 0;
	param.pmt = pmt;
	param.avStreamType = avStreamType;
	param.es = 0;
	if (SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_FIND_FIRST_ES, &param) != 0)
		return 0;
	return param.es;
}

BeMp2sysPidInfo *BeTsDemuxer::FindEsByPid(BeMp2sysPidInfo *pmt, uint16_t pid)
{
	BeMp2sysFindEsByPidParam param;

	if (m_handle == 0)
		return 0;
	param.pmt = pmt;
	param.pid = pid;
	param.es = 0;
	if (SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_FIND_ES_BY_PID, &param) != 0)
		return 0;
	return param.es;
}

int BeTsDemuxer::GetMaxPmtCount()
{
	int count;

	if (m_handle == 0)
		return -1;
	if (SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_GET_MAX_PMT_COUNT, &count) != 0)
		return -1;
	return count;
}

int BeTsDemuxer::GetBitrate()
{
	int bitrate;

	if (m_handle == 0)
		return -1;
	if (SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_GET_BITRATE, &bitrate) != 0)
		return -1;
	return bitrate;
}

void BeTsDemuxer::SetPtsOffset(SceInt64 offset)
{
	BeMp2sysPtsOffsetParam param;

	if (m_handle != 0) {
		param.offset = offset;
		SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_SET_PTS_OFFSET, &param);
	}
}

void BeTsDemuxer::AttachStreamInfo(BeStreamInfo *streamInfo)
{
	BeMp2sysAttachStreamInfoParam param;

	if (m_handle != 0) {
		param.streamInfo = streamInfo;
		SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_ATTACH_STREAM_INFO, &param);
	}
}

bool BeTsDemuxer::IsPesPid(uint16_t pid)
{
	BeMp2sysIsPesPidParam param;

	if (m_handle == 0)
		return false;
	param.pid = pid;
	if (SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_IS_PES_PID, &param) != 0)
		return false;
	return param.isPes != 0;
}

bool BeTsDemuxer::SetPesListener(uint16_t pid, BeMp2sysPesListener *listener)
{
	BeMp2sysPesListenerParam param;

	if (m_handle == 0)
		return false;
	param.pid = pid;
	param.listener = listener;
	if (SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_SET_PES_LISTENER, &param) != 0)
		return false;
	return param.result != 0;
}

int BeTsDemuxer::GetAvStreamType(uint16_t pid)
{
	BeMp2sysAvStreamTypeParam param;

	if (m_handle == 0)
		return -1;
	param.pid = pid;
	if (SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_GET_AV_STREAM_TYPE, &param) != 0)
		return -1;
	return param.avStreamType;
}

BeMp2sysSectionListener *BeTsDemuxer::GetSectionListener(uint16_t pid)
{
	BeMp2sysGetSectionListenerParam param;

	if (m_handle == 0)
		return 0;
	param.pid = pid;
	if (SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_GET_SECTION_LISTENER, &param) != 0)
		return 0;
	return param.listener;
}

bool BeTsDemuxer::SetSectionListener(uint16_t pid, BeMp2sysSectionListener *listener)
{
	BeMp2sysSetSectionListenerParam param;

	if (m_handle == 0)
		return false;
	param.pid = pid;
	param.listener = listener;
	if (SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_SET_SECTION_LISTENER, &param) != 0)
		return false;
	return param.result != 0;
}

void BeTsDemuxer::SetExtraHeaderSize(int size, bool beforeSync)
{
	BeMp2sysExtraHeaderParam param;

	if (m_handle != 0) {
		param.size = size;
		param.beforeSync = beforeSync;
		SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_SET_EXTRA_HEADER_SIZE, &param);
	}
}

int BeTsDemuxer::GetProgramCount()
{
	int count;

	if (m_handle == 0)
		return 0;
	if (SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_GET_PROGRAM_COUNT, &count) != 0)
		return 0;
	return count;
}

int BeTsDemuxer::GetEsCount(BeMp2sysPidInfo *pmt)
{
	BeMp2sysEsCountParam param;

	if (m_handle == 0)
		return 0;
	param.pmt = pmt;
	if (SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_GET_ES_COUNT, &param) != 0)
		return 0;
	return param.count;
}

bool BeTsDemuxer::SetPesState(uint16_t pid, int state)
{
	BeMp2sysPesStateParam param;

	if (m_handle == 0)
		return false;
	param.pid = pid;
	param.state = state;
	if (SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_SET_PES_STATE, &param) != 0)
		return false;
	return param.result == 1;
}

bool BeTsDemuxer::SetStreamTypeMap(uint8_t streamType, int avStreamType)
{
	BeMp2sysSetStreamTypeMapParam param;

	if (m_handle == 0)
		return false;
	param.streamType = streamType;
	param.avStreamType = avStreamType;
	if (SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_SET_STREAM_TYPE_MAP, &param) != 0)
		return false;
	return param.result == 1;
}

int BeTsDemuxer::GetStreamTypeMap(uint8_t streamType)
{
	BeMp2sysGetStreamTypeMapParam param;
	int avStreamType = -1;

	if (m_handle != 0) {
		param.streamType = streamType;
		if (SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_GET_STREAM_TYPE_MAP, &param) == 0 &&
		    param.result == 1)
			avStreamType = param.avStreamType;
	}
	return avStreamType;
}

bool BeTsDemuxer::UseDescriptors()
{
	BeMp2sysFlagsParam param;
	bool result = false;

	if (m_handle != 0) {
		param.flags = BE_MP2SYS_DEMUXER_FLAG_USE_DESCRIPTORS;
		if (SceBemp2sys_541D24AE(m_handle, BE_MP2SYS_DEMUXER_SET_FLAGS, &param) == 0)
			result = param.result == 1;
	}
	return result;
}
