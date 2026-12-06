/*
 * SceMp4's exported calls: each takes the library's lock and calls into the demuxer.
 * No Sony record names the library's files; the file's name is ours.
 */
#include "mp4_internal.h"

inline void mp4DestroyDemuxerObject(Mp4Demuxer *demux)
{
	demux->closeMovie();
	if (demux->cursors.isShallowCopy == 0) {
		if (demux->cursors.beginIter != NULL)
			delete demux->cursors.beginIter;
		if (demux->cursors.endIter != NULL)
			delete demux->cursors.endIter;
		if (demux->cursors.sentinel != NULL)
			mp4MspaceFree(demux->cursors.sentinel);
	}
	sceKernelDeleteLwMutex(&demux->cursors.mutex);
	mp4MspaceFree(demux);
}


/* =========================================================================
 * Exported SceMp4 API (21 functions)
 * ========================================================================= */
extern "C" {

Mp4Demuxer *SceMp4_05474AF0(const char *filename, SceAvPlayerFileReplacement *fileOps, SceAvPlayerMemAllocator *allocator,
                           void *memblock, SceSize size, int32_t basePriority, int32_t debugLevel)
{
	SceKernelLwMutexOptParam opt;

	g_mp4DebugLevel = debugLevel;
	if (mp4MspaceInit(size, memblock) < 0)
		return NULL;

	sceClibMemset(&g_mp4DemuxMutex, 0, sizeof(g_mp4DemuxMutex));

	Mp4Demuxer *demux = new Mp4Demuxer();
	if (demux == NULL)
		return NULL;

	if (demux->openFile(filename, fileOps, allocator, basePriority, g_mp4DebugLevel) == 0) {
		sceClibMemset(&opt, 0, sizeof(opt));
		opt.size = sizeof(opt);
		sceKernelCreateLwMutex(&g_mp4DemuxMutex, "Mp4Demux Critical ", 0, 0, &opt);
		return demux;
	}

	mp4DestroyDemuxerObject(demux);
	return NULL;
}

int SceMp4_30E49E4D(Mp4Demuxer *demux, int32_t *outTrackCount, int64_t *outDuration100us)
{
	sceKernelLockLwMutex(&g_mp4DemuxMutex, 1, NULL);
	*outDuration100us = demux->parseMovie(outTrackCount);
	sceKernelUnlockLwMutex(&g_mp4DemuxMutex, 1);
	return (*outDuration100us >= 0) ? 0 : -1;
}

int SceMp4_920623C8(Mp4Demuxer *demux)
{
	sceKernelLockLwMutex(&g_mp4DemuxMutex, 1, NULL);
	int res = demux->closeMovie();
	if (demux != NULL)
		mp4DestroyDemuxerObject(demux);
	sceKernelUnlockLwMutex(&g_mp4DemuxMutex, 1);
	sceKernelDeleteLwMutex(&g_mp4DemuxMutex);
	sceClibMemset(&g_mp4DemuxMutex, 0, sizeof(g_mp4DemuxMutex));
	mp4MspaceDestroy();
	return res;
}

int SceMp4_609E57AD(Mp4Demuxer *demux, int32_t trackIndex, bool enabled)
{
	sceKernelLockLwMutex(&g_mp4DemuxMutex, 1, NULL);
	int res = demux->setTrackEnabled(trackIndex, enabled);
	sceKernelUnlockLwMutex(&g_mp4DemuxMutex, 1);
	return res;
}

int SceMp4_D5B26179(Mp4Demuxer *demux, int32_t trackIndex, Mp4StreamDescription *outDesc)
{
	return demux->getStreamDescription(trackIndex, outDesc);
}

int SceMp4_8BE0E3D3(Mp4Demuxer *demux, uint32_t trackIndex, Mp4ExternalStreamInfo *outInfo)
{
	return demux->getExternalStreamInfo(trackIndex, outInfo);
}

int SceMp4_20A01112(Mp4Demuxer *demux, Mp4DemuxSample *outSample)
{
	sceKernelLockLwMutex(&g_mp4DemuxMutex, 1, NULL);
	int err = demux->readNextSample(outSample);
	sceKernelUnlockLwMutex(&g_mp4DemuxMutex, 1);
	if (err == MP4_OK)
		return 0;
	if (err == MP4_ERR_EOF || err == MP4_ERR_END_OF_STREAM)
		return 1;
	return -1;
}

int SceMp4_32A15788(Mp4Demuxer *demux, Mp4DemuxSample *outSample)
{
	return demux->stepKeyFrameForward(outSample);
}

int SceMp4_40C64DC0(Mp4Demuxer *demux, Mp4DemuxSample *outSample)
{
	return demux->stepKeyFrameBackward(outSample);
}

int SceMp4_96676BA0(Mp4Demuxer *demux, int32_t unused, int64_t targetTicks90k)
{
	sceKernelLockLwMutex(&g_mp4DemuxMutex, 1, NULL);
	int res = demux->seekToTime(unused, targetTicks90k);
	sceKernelUnlockLwMutex(&g_mp4DemuxMutex, 1);
	return res;
}

int SceMp4_D092A066(Mp4Demuxer *demux, void *dst)
{
	return demux->copyLastSampleData(dst);
}

int SceMp4_40351E1A(Mp4Demuxer *demux)
{
	sceKernelLockLwMutex(&g_mp4DemuxMutex, 1, NULL);
	int res = demux->resetCursors();
	sceKernelUnlockLwMutex(&g_mp4DemuxMutex, 1);
	return res;
}

int mp4ReadTrackSampleCompat(Mp4Demuxer *demux, uint32_t trackIndex, Mp4DemuxSample *outSample)
{
	return demux->readTrackSample(trackIndex, outSample);
}

int SceMp4_7B4832FE(Mp4Demuxer *demux, uint32_t *outStats)
{
	(void)demux;
	outStats[0] = 0;
	outStats[1] = 0;
	outStats[2] = 0;
	return 0;
}

uint64_t SceMp4_A7C09746(uint64_t ticks90k)
{
	return ticks90k / 90000ULL;
}

uint64_t SceMp4_6B69F900(uint64_t time100us)
{
	return (time100us * 90000ULL) / 10000ULL;
}

int SceMp4_94E1305D(Mp4Demuxer *demux)
{
	return demux->getUnsupportedModeA();
}

int SceMp4_EFE299C9(Mp4Demuxer *demux)
{
	return demux->getUnsupportedModeB();
}

int SceMp4_A870587F(Mp4Demuxer *demux)
{
	return demux->getUnsupportedModeC();
}

void SceMp4_CB91CEBC(Mp4Demuxer *demux)
{
	demux->resumeStreaming();
}

void SceMp4_D2871F1C(Mp4Demuxer *demux)
{
	demux->suspendStreaming();
}

int SceMp4_C05DFF01(Mp4Demuxer *demux)
{
	if (demux != NULL)
		return demux->abortStreaming();
	return 0;
}

} /* extern "C" */
