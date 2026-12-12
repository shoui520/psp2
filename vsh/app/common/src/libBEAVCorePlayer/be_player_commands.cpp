/* Command handlers, in the order of the player's dispatch cases. */
#include "be_core_player.h"
#include "be_adec.h"
#include "be_vdec.h"
#include "be_passthrough.h"

#define BE_PLAYER_INVALID_ARGUMENT (-3)
#define BE_PLAYER_UNKNOWN_COMMAND (-2)

int BeCorePlayer::SetRefFrames(BeCorePlayer *player, const int *frames)
{
	if (!player || !frames)
		return BE_PLAYER_INVALID_ARGUMENT;
	player->m_refFrames = *frames;
	return 0;
}

int bePlayerIsActive(BeCorePlayer *player, bool *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	*command = player->IsActive();
	return 0;
}

int bePlayerIsPlaying(BeCorePlayer *player, bool *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	*command = player->IsPlaying();
	return 0;
}

int bePlayerIsSizeUnknown(BeCorePlayer *player, bool *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	*command = player->IsSizeUnknown();
	return 0;
}

int bePlayerGetState(BeCorePlayer *player, int *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	*command = player->GetState();
	return 0;
}

int bePlayerStart(BeCorePlayer *player, bool *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	*command = player->Start();
	return 0;
}

int bePlayerClose(BeCorePlayer *player, bool *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	*command = player->Close();
	return 0;
}

int bePlayerPause(BeCorePlayer *player, bool *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	*command = player->Pause();
	return 0;
}

int bePlayerResume(BeCorePlayer *player, bool *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	*command = player->Resume();
	return 0;
}

int bePlayerStop(BeCorePlayer *player, bool *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	*command = player->Stop();
	return 0;
}

int bePlayerGetPositionMs(BeCorePlayer *player, SceUInt32 *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	*command = player->GetPositionMs();
	return 0;
}

int bePlayerGetDurationMs(BeCorePlayer *player, SceUInt32 *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	*command = player->GetDurationMs();
	return 0;
}

int bePlayerGetPlaySpeed(BeCorePlayer *player, int *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	*command = player->GetPlaySpeed();
	return 0;
}

int bePlayerSeekSeconds(BeCorePlayer *player, BePlayerSeek *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	command->success = player->SeekSeconds(command->position);
	return 0;
}

int bePlayerSetPlaySpeed(BeCorePlayer *player, BePlayerSpeed *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	command->success = player->SetPlaySpeed(command->speed, command->position);
	return 0;
}

int bePlayerSeekStopped(BeCorePlayer *player, BePlayerSeek *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	command->success = player->SeekStopped(command->position);
	return 0;
}

int bePlayerResumePlayback(BeCorePlayer *player, bool *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	*command = player->Resume();
	return 0;
}

int bePlayerPausePlayback(BeCorePlayer *player, bool *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	*command = player->Pause();
	return 0;
}

int bePlayerTogglePause(BeCorePlayer *player)
{
	if (!player)
		return BE_PLAYER_INVALID_ARGUMENT;
	player->TogglePause();
	return 0;
}

int bePlayerIsPlayable(BeCorePlayer *player, bool *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	*command = player->IsPlayable();
	return 0;
}

int BeCorePlayer::QueryType(BeCorePlayer *player, int *type)
{
	if (!player || !type)
		return BE_PLAYER_INVALID_ARGUMENT;
	*type = 0;
	switch (player->m_type) {
	case 1: *type = 1; break;
	case 2: *type = 2; break;
	case 3: *type = 3; break;
	case 4: *type = 4; break;
	case 5: *type = 5; break;
	}
	return 0;
}

int BeCorePlayer::QueryBufferEnd(BeCorePlayer *player, SceUInt64 *end)
{
	if (!player || !end)
		return BE_PLAYER_INVALID_ARGUMENT;
	*end = player->m_bufferEnd;
	return 0;
}

int BeCorePlayer::QueryBufferRange(BeCorePlayer *player, BePlayerBufferRange *range)
{
	if (!player || !range)
		return BE_PLAYER_INVALID_ARGUMENT;
	range->start = player->m_bufferStart;
	range->end = player->m_bufferEnd;
	range->valid = true;
	return 0;
}

int bePlayerGetStreamSize(BeCorePlayer *player, SceInt64 *size)
{
	if (!player || !size)
		return BE_PLAYER_INVALID_ARGUMENT;
	*size = player->GetStreamSize();
	return 0;
}

int bePlayerGetAudioFrame(BeCorePlayer *player, BePlayerFrameRequest<BePlayerAudioFrame> *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	if (!command->frame)
		return BE_PLAYER_INVALID_ARGUMENT;
	BePayload *payload = player->GetAudioInfo();
	if (payload) {
		command->frame->payload = payload;
		BePlayerAudioFrame *frame = command->frame;
		command->success = true;
		frame->data = payload->m_data;
		frame->hasFormat = false;
		command->frame->size = payload->m_size;
		if (payload->m_links && payload->m_links->FindByKind(BE_DESC_KIND_AFRAME)) {
			BeAudioFrameDesc *desc = static_cast<BeAudioFrameDesc *>(
				payload->m_links->FindByKind(BE_DESC_KIND_AFRAME)->m_desc);
			if (desc) {
				frame = command->frame;
				frame->sampleRate = desc->m_data.sampleRate;
				frame->channels = desc->m_data.channels;
				frame->hasFormat = true;
				frame->samplesPerChannel = (desc->m_data.capacity / desc->m_data.channels) >> 1;
			}
		}
	} else {
		command->success = false;
	}
	return 0;
}

int bePlayerGetVideoFrame(BeCorePlayer *player, BePlayerFrameRequest<BePlayerVideoFrame> *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	BePlayerVideoFrame *frame = command->frame;
	if (!frame)
		return BE_PLAYER_INVALID_ARGUMENT;
	g_beClibMemset(frame, 0, sizeof(*frame));
	BePlayerVideoInfo info;
	info.data = 0;
	info.payload = 0;
	command->success = player->GetVideoInfo(&info);
	command->frame->payload = info.payload;
	command->frame->data = info.data;
	command->frame->pitch = info.pitch;
	command->frame->width = info.width;
	command->frame->height = info.height;
	command->frame->available = info.available;
	command->frame->hasPts = info.hasPts;
	command->frame->pts = info.pts;
	command->frame->displayWidth = info.displayWidth;
	command->frame->displayHeight = info.displayHeight;
	command->frame->sarWidth = info.sarWidth;
	command->frame->sarHeight = info.sarHeight;
	command->frame->aspectWidth = info.aspectWidth;
	command->frame->aspectHeight = info.aspectHeight;
	command->frame->interlaced = info.interlaced;
	BePayload *payload = info.payload;
	if (payload && payload->m_links && payload->m_links->FindByKind(BE_DESC_KIND_VFRAME_CROP)) {
		BeVideoCropDesc *desc = static_cast<BeVideoCropDesc *>(
			payload->m_links->FindByKind(BE_DESC_KIND_VFRAME_CROP)->m_desc);
		if (desc) {
			command->frame->cropLeft = desc->m_data.left;
			command->frame->cropRight = desc->m_data.right;
			command->frame->cropTop = desc->m_data.top;
			command->frame->cropBottom = desc->m_data.bottom;
		}
	}
	return 0;
}

int bePlayerGetVideoSignal(BeCorePlayer *player, BePlayerVideoSignal *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	g_beClibMemset(&command->signal, 0, sizeof(command->signal));
	command->valid = false;
	BePayload *payload = command->payload;
	if (!payload || !payload->m_links)
		return 0;
	if (payload->m_links->FindByKind(BE_DESC_KIND_VFRAME_SIGNAL)) {
		BeVideoSignalDesc *desc = static_cast<BeVideoSignalDesc *>(
			payload->m_links->FindByKind(BE_DESC_KIND_VFRAME_SIGNAL)->m_desc);
		if (desc && desc->m_data.count) {
			const BeVideoSignal &signal = desc->m_data.signals[0];
			command->signal.colourPrimaries = signal.colourPrimaries;
			command->signal.transferCharacteristics = signal.transferCharacteristics;
			command->signal.matrixCoefficients = signal.matrixCoefficients;
			command->signal.fullRange = signal.videoFullRange;
			command->valid = true;
		}
	}
	if (payload->m_links->FindByKind(BE_DESC_KIND_VFRAME_FIELDS)) {
		BeVideoFieldsDesc *desc = static_cast<BeVideoFieldsDesc *>(
			payload->m_links->FindByKind(BE_DESC_KIND_VFRAME_FIELDS)->m_desc);
		if (desc) {
			command->signal.picStruct[0] = desc->m_data.picStruct[0];
			command->signal.picStruct[1] = desc->m_data.picStruct[1];
			command->signal.ctType = desc->m_data.ctType;
			command->valid = true;
		}
	}
	return 0;
}

int bePlayerSetFrameMemory(BeCorePlayer *player, BePlayerFrameBuffers *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	command->success = player->SetFrameMemory(command->width, command->height, command->count, command->memory);
	return 0;
}

int bePlayerSetFrameBuffers(BeCorePlayer *player, BePlayerFrameBuffers *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	command->success = player->SetFrameBuffers(command->width, command->height, command->count, command->buffers);
	return 0;
}

int bePlayerSetSourcePath(BeCorePlayer *player, BePlayerPath *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	command->success = player->SetSourcePath(command->path);
	return 0;
}

int bePlayerSetCache(BeCorePlayer *player, BePlayerCache *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	command->success = player->SetCache(command->path, command->size, command->flags,
					   command->chunkSize, command->priority);
	return 0;
}

int bePlayerSetHttpConfig(BeCorePlayer *player, BePlayerPath *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	command->success = player->SetHttpConfig(command->path);
	return 0;
}

int bePlayerIsVideo(BeCorePlayer *player, BePlayerPath *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	command->success = player->IsVideo(command->path);
	return 0;
}

int bePlayerReset(BeCorePlayer *player)
{
	if (!player)
		return BE_PLAYER_INVALID_ARGUMENT;
	player->Reset();
	return 0;
}

int bePlayerSetVariant(BeCorePlayer *player, BePlayerVariant *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	command->success = player->SetVariant(command->mode, command->argument, command->minimum, command->maximum);
	return 0;
}

int bePlayerSetDecoderMemory(BeCorePlayer *player, BePlayerDecoderMemory *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	player->SetDecoderMemory(command->offset, command->size);
	command->success = true;
	return 0;
}

int BeCorePlayer::SetEventListener(BeCorePlayer *player, BeListenerRequest<LsEventListener> *request)
{
	if (!player || !request)
		return BE_PLAYER_INVALID_ARGUMENT;
	player->m_eventListener = request->listener;
	request->success = true;
	return 0;
}

int BeCorePlayer::SetStreamListener(BeCorePlayer *player, BeListenerRequest<void> *request)
{
	if (!player || !request)
		return BE_PLAYER_INVALID_ARGUMENT;
	player->m_streamListener = request->listener;
	request->success = true;
	return 0;
}

int BeCorePlayer::SetProfileListener(BeCorePlayer *player, BeListenerRequest<BeAvcProfileListener> *request)
{
	if (!player || !request)
		return BE_PLAYER_INVALID_ARGUMENT;
	player->m_profileListener = request->listener;
	request->success = true;
	return 0;
}

int bePlayerGetBufferPercent(BeCorePlayer *player, int *percent)
{
	if (!player || !percent)
		return BE_PLAYER_INVALID_ARGUMENT;
	*percent = player->GetBufferPercent();
	return 0;
}

int bePlayerSetCaptionDelay(BeCorePlayer *player, BePlayerCaptionDelay *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	command->success = player->SetCaptionDelay(command->delayMs);
	return 0;
}

int bePlayerGetCaptionDelay(BeCorePlayer *player, int *delayMs)
{
	if (!player || !delayMs)
		return BE_PLAYER_INVALID_ARGUMENT;
	*delayMs = player->GetCaptionDelay();
	return 0;
}

int bePlayerSetTracks(BeCorePlayer *player, BePlayerTracks *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	command->success = player->SetTracks(command->audioId, command->captionId);
	return 0;
}

int bePlayerGetCaptionTracks(BeCorePlayer *player, BePlayerCaptionList *command)
{
	if (!player || !command || !command->tracks || command->count <= 0)
		return BE_PLAYER_INVALID_ARGUMENT;
	BePlayerCaptionTrack *tracks = new BePlayerCaptionTrack[command->count];
	if (!tracks)
		return -1;

	int count = player->GetCaptionTracks(tracks, command->count);
	for (int i = 0; i < count; ++i) {
		command->tracks[i].id = tracks[i].id;
		g_beClibMemcpy(command->tracks[i].language, tracks[i].language, sizeof(tracks[i].language));
		command->tracks[i].selected = tracks[i].selected;
	}
	command->count = count;
	delete[] tracks;
	return 0;
}

int bePlayerGetCaptionTrackCount(BeCorePlayer *player, int *count)
{
	if (!player || !count)
		return BE_PLAYER_INVALID_ARGUMENT;
	*count = player->GetCaptionTrackCount();
	return 0;
}

int bePlayerGetAudioTracks(BeCorePlayer *player, BePlayerAudioList *command)
{
	if (!player || !command || !command->tracks || command->count <= 0)
		return BE_PLAYER_INVALID_ARGUMENT;
	BePlayerAudioTrack *tracks = new BePlayerAudioTrack[command->count];
	if (!tracks)
		return -1;

	int count = player->GetAudioTracks(tracks, command->count);
	for (int i = 0; i < count; ++i) {
		command->tracks[i].id = tracks[i].id;
		command->tracks[i].streamKind = tracks[i].streamKind;
		g_beClibMemcpy(command->tracks[i].language, tracks[i].language, sizeof(tracks[i].language));
		command->tracks[i].selected = tracks[i].selected;
	}
	command->count = count;
	delete[] tracks;
	return 0;
}

int bePlayerGetAudioTrackCount(BeCorePlayer *player, int *count)
{
	if (!player || !count)
		return BE_PLAYER_INVALID_ARGUMENT;
	*count = player->GetAudioTrackCount();
	return 0;
}

int BeCorePlayer::QueryComponent(BeCorePlayer *player, BePlayerComponentQuery *query)
{
	if (!player || !query || !query->result)
		return BE_PLAYER_INVALID_ARGUMENT;

	void *result = query->result;
	switch (query->kind) {
	case BePlayerComponentQuery::Ringbuf: {
		BeRingbufInfo *info = player->GetRingbufInfo();
		if (!info)
			return -1;
		BePlayerRingbufInfo *out = static_cast<BePlayerRingbufInfo *>(result);
		out->windowOffset = info->m_windowOffset;
		out->size = info->m_size;
		out->position = info->m_position;
		out->level = info->m_level;
		out->bitrate = info->m_bitrate;
		out->averageBitrate = info->m_averageBitrate;
		return 0;
	}
	case BePlayerComponentQuery::Demux: {
		BeComponentInfo *info = player->GetDemuxInfo();
		if (!info)
			return -1;
		SceInt64 *rate = static_cast<SceInt64 *>(result);
		switch (player->m_type) {
		case 1:
			*rate = static_cast<BeTsdecInfo *>(info)->m_bitrate;
			return 0;
		case 2:
			*rate = static_cast<BeIsobmfdecInfo *>(info)->m_bitrate;
			return 0;
		case 3:
		case 4:
			*rate = static_cast<BePassThroughInfo *>(info)->m_bitrate;
			return 0;
		default:
			return -1;
		}
	}
	case BePlayerComponentQuery::AudioAu: {
		BeAubufInfo *info = player->GetAubufInfo(0);
		if (!info)
			return -1;
		BePlayerAuBufferInfo *out = static_cast<BePlayerAuBufferInfo *>(result);
		out->capacity = info->m_capacity;
		out->readOffset = info->m_readOffset;
		out->sentOffset = info->m_sentOffset;
		out->dataSize = info->m_dataSize;
		out->queued = info->m_queued;
		return 0;
	}
	case BePlayerComponentQuery::VideoAu: {
		BeAubufInfo *info = player->GetAubufInfo(1);
		if (!info)
			return -1;
		BePlayerAuBufferInfo *out = static_cast<BePlayerAuBufferInfo *>(result);
		out->capacity = info->m_capacity;
		out->readOffset = info->m_readOffset;
		out->sentOffset = info->m_sentOffset;
		out->dataSize = info->m_dataSize;
		out->queued = info->m_queued;
		return 0;
	}
	case BePlayerComponentQuery::AudioFrames: {
		BeAframebufInfo *info = player->GetAframebufInfo();
		if (!info)
			return -1;
		BePlayerFrameBufferInfo *out = static_cast<BePlayerFrameBufferInfo *>(result);
		out->frameSize = info->m_frameSize;
		out->frameCount = info->m_frameCount;
		out->holdCount = info->m_holdCount;
		out->freeCount = info->m_freeCount;
		out->usedCount = info->m_usedCount;
		return 0;
	}
	case BePlayerComponentQuery::VideoFrames: {
		BeVframebufInfo *info = player->GetVframebufInfo();
		if (!info)
			return -1;
		BePlayerFrameBufferInfo *out = static_cast<BePlayerFrameBufferInfo *>(result);
		out->frameSize = info->m_frameSize;
		out->frameCount = info->m_frameCount;
		out->holdCount = info->m_holdCount;
		out->freeCount = info->m_freeCount;
		out->usedCount = info->m_usedCount;
		return 0;
	}
	default:
		return BE_PLAYER_INVALID_ARGUMENT;
	}
}

int bePlayerNextAudioTrack(BeCorePlayer *player, bool *success)
{
	if (!player || !success)
		return BE_PLAYER_INVALID_ARGUMENT;
	*success = player->NextAudioTrack();
	return 0;
}

int bePlayerPreviousAudioTrack(BeCorePlayer *player, bool *success)
{
	if (!player || !success)
		return BE_PLAYER_INVALID_ARGUMENT;
	*success = player->PreviousAudioTrack();
	return 0;
}

int bePlayerGetCaptionText(BeCorePlayer *player, BePlayerCaptionText *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	if (!command->text || command->size <= 0)
		return BE_PLAYER_INVALID_ARGUMENT;
	command->success = player->GetCaptionText(command->text, command->size, &command->pts);
	return 0;
}

int bePlayerOpenUrl(BeCorePlayer *player, BePlayerOpenUrl *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	int type = 0;
	switch (command->type) {
	case 1: type = 1; break;
	case 2: type = 2; break;
	case 3: type = 3; break;
	case 4: type = 4; break;
	case 5: type = 5; break;
	}
	command->success = player->Open(type, command->url, command->param);
	return 0;
}

int bePlayerStartMovie(BeCorePlayer *player, BePlayerStartMovie *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	command->success = player->StartMovie(command->url, command->start);
	return 0;
}

int bePlayerStartMovieWithType(BeCorePlayer *player, BePlayerStartMovieWithType *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	int type = 0;
	switch (command->type) {
	case 1: type = 1; break;
	case 2: type = 2; break;
	case 3: type = 3; break;
	case 4: type = 4; break;
	case 5: type = 5; break;
	}
	command->success = player->StartMovie(type, command->url, command->start);
	return 0;
}

int bePlayerOpenStream(BeCorePlayer *player, BePlayerOpenStream *command)
{
	if (!player || !command)
		return BE_PLAYER_INVALID_ARGUMENT;
	int type = 0;
	switch (command->type) {
	case 1: type = 1; break;
	case 2: type = 2; break;
	case 3: type = 3; break;
	case 4: type = 4; break;
	case 5: type = 5; break;
	}
	command->success = player->Open(type, command->stream, command->closeStream, command->param);
	return 0;
}

/* The player API: one command and its argument block, answered with the handler's result. */
extern "C" int SceBEAVCorePlayer_55D39AE7(BeCorePlayer *player, int command, void *argument)
{
	int result = BE_PLAYER_UNKNOWN_COMMAND;

	switch (command) {
	case 0:
		result = bePlayerSetFrameMemory(player, static_cast<BePlayerFrameBuffers *>(argument));
		break;
	case 1:
		result = bePlayerSetFrameBuffers(player, static_cast<BePlayerFrameBuffers *>(argument));
		break;
	case 2:
		result = BeCorePlayer::SetRefFrames(player, static_cast<const int *>(argument));
		break;
	case 3:
		result = bePlayerSetSourcePath(player, static_cast<BePlayerPath *>(argument));
		break;
	case 4:
		result = bePlayerSetCache(player, static_cast<BePlayerCache *>(argument));
		break;
	case 5:
		result = bePlayerSetHttpConfig(player, static_cast<BePlayerPath *>(argument));
		break;
	case 6:
		result = bePlayerIsVideo(player, static_cast<BePlayerPath *>(argument));
		break;
	case 7:
		result = bePlayerStartMovie(player, static_cast<BePlayerStartMovie *>(argument));
		break;
	case 8:
		result = bePlayerStartMovieWithType(player, static_cast<BePlayerStartMovieWithType *>(argument));
		break;
	case 9:
		result = bePlayerReset(player);
		break;
	case 10:
		result = bePlayerIsActive(player, static_cast<bool *>(argument));
		break;
	case 11:
		result = bePlayerIsPlaying(player, static_cast<bool *>(argument));
		break;
	case 12:
		result = bePlayerIsSizeUnknown(player, static_cast<bool *>(argument));
		break;
	case 13:
		result = bePlayerGetState(player, static_cast<int *>(argument));
		break;
	case 14:
		result = bePlayerOpenUrl(player, static_cast<BePlayerOpenUrl *>(argument));
		break;
	case 15:
		result = bePlayerOpenStream(player, static_cast<BePlayerOpenStream *>(argument));
		break;
	case 16:
		result = bePlayerStart(player, static_cast<bool *>(argument));
		break;
	case 17:
		result = bePlayerClose(player, static_cast<bool *>(argument));
		break;
	case 18:
		result = bePlayerPause(player, static_cast<bool *>(argument));
		break;
	case 19:
		result = bePlayerResume(player, static_cast<bool *>(argument));
		break;
	case 20:
		result = bePlayerStop(player, static_cast<bool *>(argument));
		break;
	case 21:
		result = bePlayerGetAudioFrame(player, static_cast<BePlayerFrameRequest<BePlayerAudioFrame> *>(argument));
		break;
	case 22:
		result = bePlayerGetVideoFrame(player, static_cast<BePlayerFrameRequest<BePlayerVideoFrame> *>(argument));
		break;
	case 23:
		result = bePlayerGetCaptionText(player, static_cast<BePlayerCaptionText *>(argument));
		break;
	case 24:
		result = bePlayerGetPositionMs(player, static_cast<SceUInt32 *>(argument));
		break;
	case 25:
		result = bePlayerGetDurationMs(player, static_cast<SceUInt32 *>(argument));
		break;
	case 26:
		result = bePlayerGetPlaySpeed(player, static_cast<int *>(argument));
		break;
	case 27:
		result = bePlayerSeekSeconds(player, static_cast<BePlayerSeek *>(argument));
		break;
	case 28:
		result = bePlayerSetPlaySpeed(player, static_cast<BePlayerSpeed *>(argument));
		break;
	case 29:
		result = bePlayerSeekStopped(player, static_cast<BePlayerSeek *>(argument));
		break;
	case 30:
		result = BeCorePlayer::QueryType(player, static_cast<int *>(argument));
		break;
	case 31:
		result = bePlayerResumePlayback(player, static_cast<bool *>(argument));
		break;
	case 32:
		result = bePlayerPausePlayback(player, static_cast<bool *>(argument));
		break;
	case 33:
		result = bePlayerTogglePause(player);
		break;
	case 34:
		result = bePlayerPreviousAudioTrack(player, static_cast<bool *>(argument));
		break;
	case 35:
		result = bePlayerNextAudioTrack(player, static_cast<bool *>(argument));
		break;
	case 36:
		result = bePlayerGetStreamSize(player, static_cast<SceInt64 *>(argument));
		break;
	case 37:
		result = BeCorePlayer::QueryBufferEnd(player, static_cast<SceUInt64 *>(argument));
		break;
	case 38:
		result = BeCorePlayer::QueryBufferRange(player, static_cast<BePlayerBufferRange *>(argument));
		break;
	case 39:
		result = bePlayerGetBufferPercent(player, static_cast<int *>(argument));
		break;
	case 40:
		result = BeCorePlayer::QueryComponent(player, static_cast<BePlayerComponentQuery *>(argument));
		break;
	case 41:
		result = bePlayerGetAudioTrackCount(player, static_cast<int *>(argument));
		break;
	case 42:
		result = bePlayerGetAudioTracks(player, static_cast<BePlayerAudioList *>(argument));
		break;
	case 43:
		result = bePlayerGetCaptionTrackCount(player, static_cast<int *>(argument));
		break;
	case 44:
		result = bePlayerGetCaptionTracks(player, static_cast<BePlayerCaptionList *>(argument));
		break;
	case 45:
		result = bePlayerSetTracks(player, static_cast<BePlayerTracks *>(argument));
		break;
	case 46:
		result = bePlayerGetCaptionDelay(player, static_cast<int *>(argument));
		break;
	case 47:
		result = bePlayerSetCaptionDelay(player, static_cast<BePlayerCaptionDelay *>(argument));
		break;
	case 48:
		result = BeCorePlayer::SetEventListener(player,
			static_cast<BeListenerRequest<LsEventListener> *>(argument));
		break;
	case 49:
		result = BeCorePlayer::SetStreamListener(player, static_cast<BeListenerRequest<void> *>(argument));
		break;
	case 50:
		result = BeCorePlayer::SetProfileListener(player,
			static_cast<BeListenerRequest<BeAvcProfileListener> *>(argument));
		break;
	case 51:
		result = bePlayerIsPlayable(player, static_cast<bool *>(argument));
		break;
	case 52:
		result = bePlayerGetVideoSignal(player, static_cast<BePlayerVideoSignal *>(argument));
		break;
	case 53:
		result = bePlayerSetVariant(player, static_cast<BePlayerVariant *>(argument));
		break;
	case 54:
		result = bePlayerSetDecoderMemory(player, static_cast<BePlayerDecoderMemory *>(argument));
		break;
	}
	return result;
}
