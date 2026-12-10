/*
 * SceVideoProfilerMp4FflHndl: an MP4 file opened through SceLibFflMp4, over the profiler's
 * file read cache or a stream in memory. The lists SceLibFflMp4 makes are kept by the key they
 * were asked for and released on close.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_MP4_FFL_HNDL_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_MP4_FFL_HNDL_H

#include <scetypes.h>
#include <fflmp4.h>
#include <memory/heap_allocator.h>
#include <thread/thread.h>

#include "ffl_vu_mp4.h"
#include "videoprofiler_error.h"
#include "videoprofiler_memory.h"
#include "videoprofiler_path.h"

class VideoProfilerStream;
class VideoProfilerFileReadCache;

/* SceLibFflMp4's FF4 session */
extern "C" int Ff4CreateSession(const FflVuMp4Callbacks *callbacks, Ff4SessionImpl **session);
extern "C" int Ff4DestroySession(Ff4SessionImpl *session);

/* what Open reads the file through */
#define VIDEO_PROFILER_MP4_FFL_FILE	0
#define VIDEO_PROFILER_MP4_FFL_MEMORY	2

/* the lists of one kind SceLibFflMp4 made, by the key they were asked for */
template <typename Key, typename Value>
class VideoProfilerFflListCache {
public:
	struct Node {
		Key key;
		Value value;
		Node *next;
	};

	VideoProfilerFflListCache() : m_head(NULL), m_count(0) {}

	~VideoProfilerFflListCache() { Clear(); }

	Value *Find(const Key &key)
	{
		Node *node = m_head;
		for (int i = 0; i < m_count; i++) {
			if (node->key == key)
				return &node->value;
			node = node->next;
		}
		return NULL;
	}

	Value *GetAt(int index)
	{
		Node *node = m_head;
		for (int i = 0; i < m_count; i++) {
			if (i == index)
				return &node->value;
			node = node->next;
		}
		return NULL;
	}

	void Add(const Key &key, Value value)
	{
		Node *node = new (VideoProfilerGetHeap()) Node;
		node->key = key;
		node->value = value;
		node->next = NULL;

		Node *last = m_head;
		for (int i = 0; i < m_count && last != NULL; i++) {
			if (last->next == NULL) {
				last->next = node;
				m_count++;
				return;
			}
			last = last->next;
		}
		m_head = node;
		m_count++;
	}

	void Clear()
	{
		if (m_count != 0) {
			Node *node = m_head;
			m_head = NULL;
			for (int i = 0; i < m_count; i++) {
				if (node != NULL) {
					Node *next = node->next;
					delete node;
					node = next;
				}
			}
		}
		m_count = 0;
	}

	int GetCount() { return m_count; }

private:
	Node *m_head;
	int m_count;
};

/* a track reference list's key */
struct VideoProfilerFflTrefKey {
	SceUInt32 track;
	SceUInt32 type;

	bool operator==(const VideoProfilerFflTrefKey &other) const
	{
		return track == other.track && type == other.type;
	}
};

/* an object descriptor list's key */
struct VideoProfilerFflSampleKey {
	SceUInt32 track;
	SceUInt32 sample;

	bool operator==(const VideoProfilerFflSampleKey &other) const
	{
		return track == other.track && sample == other.sample;
	}
};

/* a box list's key: the part of the file it covers */
struct VideoProfilerFflRangeKey {
	SceUInt64 offset;
	SceUInt64 size;

	bool operator==(const VideoProfilerFflRangeKey &other) const
	{
		return offset == other.offset && size == other.size;
	}
};

class VideoProfilerMp4FflHndl {
public:
	VideoProfilerMp4FflHndl();
	VideoProfilerMp4FflHndl(const char *path);
	int Close();
	~VideoProfilerMp4FflHndl();
	int Open(SceUInt32 memorySize, SceUInt32 bufferSize, int type, const char *source);
	int Reopen();
	int GetOpenError();
	Ff4SessionImpl *GetSession();
	FflMp4File *GetFile();
	void Lock();
	void Unlock();
	FflMp4MtdtList *GetMtdtList(SceUInt32 track);
	FflMp4MtdfList *GetMtdfList(SceUInt32 track);
	FflMp4MtsmList *GetMtsmList();
	FflMp4TrefList *GetTrefList(SceUInt32 track, SceUInt32 type);
	VuMp4ElstList *GetElstList(SceUInt32 track);
	VuMp4DrefList *GetDrefList(SceUInt32 track);
	FflMp4SampleDescList *GetSampleDescList(SceUInt32 track);
	Ff4MetaDataList *GetOdList(SceUInt32 track, SceUInt32 sample);
	FflMp4UuidList *GetUuidList(SceUInt64 offset, SceUInt64 size);
	VuMp4BoxList *GetBoxList(SceUInt64 offset, SceUInt64 size);
	int SetTrackDuration(SceUInt32 track, bool withFragments) __attribute__((noinline));
	int OpenTrack(SceUInt32 track);
	int CloseTrack(SceUInt32 track);

private:
	/* the open error, kept as the last error */
	int CheckOpened()
	{
		int error = VIDEO_PROFILER_ERROR_NOT_READY;
		if (m_session != NULL)
			error = m_openError;
		m_lastError = error;
		return error;
	}

public:
	union {
		VideoProfilerFileReadCache *m_cache;
		VideoProfilerStream *m_stream;
	};
	char m_path[VIDEO_PROFILER_PATH_MAX];
	Ff4SessionImpl *m_session;
	FflMp4File *m_file;
	FflMp4MtsmList *m_mtsmList;
	VideoProfilerFflListCache<SceUInt32, FflMp4MtdtList *> m_mtdtLists;
	VideoProfilerFflListCache<SceUInt32, FflMp4MtdfList *> m_mtdfLists;
	VideoProfilerFflListCache<VideoProfilerFflTrefKey, FflMp4TrefList *> m_trefLists;
	VideoProfilerFflListCache<SceUInt32, VuMp4ElstList *> m_elstLists;
	VideoProfilerFflListCache<SceUInt32, VuMp4DrefList *> m_drefLists;
	VideoProfilerFflListCache<SceUInt32, FflMp4SampleDescList *> m_sampleDescLists;
	VideoProfilerFflListCache<VideoProfilerFflSampleKey, Ff4MetaDataList *> m_odLists;
	VideoProfilerFflListCache<VideoProfilerFflRangeKey, FflMp4UuidList *> m_uuidLists;
	VideoProfilerFflListCache<VideoProfilerFflRangeKey, VuMp4BoxList *> m_boxLists;
	int m_openError;
	int m_lastError;
	SceUInt32 m_boxes;		/* FFLMP4_HAS_* */
	SceUInt32 m_reserved;
	paf::thread::Mutex m_mutex;
	paf::thread::Mutex m_internalMutex;
	int m_type;			/* VIDEO_PROFILER_MP4_FFL_* */
	SceUInt32 m_reservedTail;
};

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_MP4_FFL_HNDL_H */
