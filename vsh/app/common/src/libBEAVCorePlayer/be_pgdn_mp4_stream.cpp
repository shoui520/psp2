/*
 * BECore's progressive-download stream: the source stream is copied into a cache file on a
 * thread; reads, seeks and positioned reads go to the cache as far as it has been written.
 */
#include <kernel/threadmgr.h>
#include "be_log.h"
#include "be_os.h"
#include "be_pgdn_mp4_stream.h"

#define BE_PGDN_MP4_LOG_INFO	1
#define BE_PGDN_MP4_LOG_ERROR	2

BePgdnMp4Stream::BePgdnMp4Stream()
{
	m_opened = false;
	m_source = 0;
	m_writer = 0;
	m_totalSize = 0;
	m_reader = 0;
	m_downloadedSize = 0;
	m_sourceOption = 0;
	m_thread = 0;
	m_mutex = 0;
	m_writerOption = 0;
	m_sourceOptionSize = 0;
	m_readerOption = 0;
	m_writerOptionSize = 0;
	m_readerOptionSize = 0;
	g_beOsClib.memset(m_cachePath, 0, sizeof(m_cachePath));
	m_newCache = false;
	m_threadPriority = BE_PGDN_MP4_THREAD_PRIORITY;
	m_threadStackSize = BE_PGDN_MP4_THREAD_STACK_SIZE;
	m_listener = 0;
	m_sourceOptionCopy = 0;
	m_writerOptionCopy = 0;
	m_readerOptionCopy = 0;
	m_perm = 0;
	m_capabilities |= BE_STREAM_READ;
	m_mutex = beOsMutexCreate();
}

void BePgdnMp4Stream::ClearOption()
{
	if (m_sourceOptionCopy != 0) {
		delete[] (char *)m_sourceOptionCopy;
		m_sourceOptionCopy = 0;
	}
	if (m_writerOptionCopy != 0) {
		delete[] (char *)m_writerOptionCopy;
		m_writerOptionCopy = 0;
	}
	if (m_readerOptionCopy != 0) {
		delete[] (char *)m_readerOptionCopy;
		m_readerOptionCopy = 0;
	}
	m_sourceOption = 0;
	m_writerOption = 0;
	m_sourceOptionSize = 0;
	m_readerOption = 0;
	m_writerOptionSize = 0;
	m_readerOptionSize = 0;
	g_beOsClib.memset(m_cachePath, 0, sizeof(m_cachePath));
	m_newCache = false;
	m_listener = 0;
	m_threadPriority = BE_PGDN_MP4_THREAD_PRIORITY;
	m_threadStackSize = BE_PGDN_MP4_THREAD_STACK_SIZE;
}

void BePgdnMp4Stream::CloseStreams()
{
	if (m_reader != 0) {
		m_reader->Close();
		if (m_reader != 0)
			delete m_reader;
		m_reader = 0;
	}
	if (m_writer != 0) {
		m_writer->Close();
		if (m_writer != 0)
			delete m_writer;
		m_writer = 0;
	}
	if (m_source != 0) {
		m_source->Close();
		if (m_source != 0)
			delete m_source;
		m_source = 0;
	}
}

void BePgdnMp4Stream::Close()
{
	if (m_opened) {
		m_opened = false;
		if (m_thread != 0) {
			beOsThreadJoin(m_thread);
			m_thread = 0;
		}
		beOsMutexLock(m_mutex);
		CloseStreams();
		ClearOption();
		beOsMutexUnlock(m_mutex);
	}
}

BePgdnMp4Stream::~BePgdnMp4Stream()
{
	Close();
	beOsMutexDelete(m_mutex);
}

bool BePgdnMp4Stream::SetOption(const BePgdnMp4Option *option)
{
	if (option == 0)
		return false;
	m_sourceOption = 0;
	m_writerOption = 0;
	m_sourceOptionSize = 0;
	m_readerOption = 0;
	m_writerOptionSize = 0;
	m_readerOptionSize = 0;
	g_beOsClib.memset(m_cachePath, 0, sizeof(m_cachePath));
	m_newCache = false;
	m_threadPriority = BE_PGDN_MP4_THREAD_PRIORITY;
	m_threadStackSize = BE_PGDN_MP4_THREAD_STACK_SIZE;
	m_listener = 0;
	m_sourceOptionSize = option->sourceOptionSize;
	if (m_sourceOptionSize > 0) {
		m_sourceOptionCopy = new char[m_sourceOptionSize];
		if (m_sourceOptionCopy == 0)
			return false;
		g_beOsClib.memcpy(m_sourceOptionCopy, option->sourceOption, m_sourceOptionSize);
		m_sourceOption = m_sourceOptionCopy;
	}
	m_readerOptionSize = option->readerOptionSize;
	if (m_readerOptionSize > 0) {
		m_readerOptionCopy = new char[m_readerOptionSize];
		if (m_readerOptionCopy == 0)
			return false;
		g_beOsClib.memcpy(m_readerOptionCopy, option->readerOption, m_readerOptionSize);
		m_readerOption = m_readerOptionCopy;
	}
	m_writerOptionSize = option->writerOptionSize;
	if (m_writerOptionSize > 0) {
		m_writerOptionCopy = new char[m_writerOptionSize];
		if (m_writerOptionCopy == 0)
			return false;
		g_beOsClib.memcpy(m_writerOptionCopy, option->writerOption, m_writerOptionSize);
		m_writerOption = m_writerOptionCopy;
	}
	g_beOsClib.strncpy(m_cachePath, option->cachePath, sizeof(m_cachePath));
	m_threadPriority = option->threadPriority;
	m_newCache = option->newCache;
	m_threadStackSize = option->threadStackSize;
	m_listener = option->listener;
	return true;
}

bool BePgdnMp4Stream::IsPgdnMp4Url(const char *url)
{
	return g_beOsClib.strncmp(url, BE_PGDN_MP4_SCHEME, g_beOsClib.strlen(BE_PGDN_MP4_SCHEME)) == 0;
}

bool BePgdnMp4Stream::Open(const char *url, int perm, const BeStreamOption *option)
{
	const BePgdnMp4Option *pgdnOption = (const BePgdnMp4Option *)option;
	const char *sourceUrl;
	BeRandomAccessStream *stream;
	SceInt64 position;

	if (m_opened)
		return false;
	if (g_beOsClib.strncmp(url, BE_PGDN_MP4_SCHEME, g_beOsClib.strlen(BE_PGDN_MP4_SCHEME)) != 0 || pgdnOption == 0)
		return false;
	beOsMutexLock(m_mutex);
	if (!SetOption(pgdnOption)) {
		ClearOption();
		beOsMutexUnlock(m_mutex);
		return false;
	}
	sourceUrl = url + g_beOsClib.strlen(BE_PGDN_MP4_SCHEME);
	stream = (BeRandomAccessStream *)beStreamCreate(sourceUrl);
	if (stream == 0 || (stream->GetCapabilities() & BE_STREAM_RANDOM_ACCESS) == 0) {
		beLog(BE_PGDN_MP4_LOG_ERROR,
			"[BECore] \x1b[31mSource Stream[0x%08x/%s] is NULL or doesn't support RANDOMACCESS\n\x1b[0m",
			stream, sourceUrl);
		if (stream != 0)
			delete stream;
		goto error;
	}
	m_source = stream;
	if (!m_source->Open(sourceUrl, perm, (const BeStreamOption *)m_sourceOption)) {
		beLog(BE_PGDN_MP4_LOG_ERROR, "[BECore] \x1b[31mSource Stream[%s] open fail.\n\x1b[0m", sourceUrl);
		goto error;
	}
	stream = (BeRandomAccessStream *)beStreamCreate(m_cachePath);
	if (stream == 0 || (stream->GetCapabilities() & BE_STREAM_RANDOM_ACCESS) == 0) {
		beLog(BE_PGDN_MP4_LOG_ERROR,
			"[BECore] \x1b[31mDestWrite Stream[0x%08x/%s] is NULL or doesn't support RANDOMACCESS!\n\x1b[0m",
			stream, m_cachePath);
		if (stream != 0)
			delete stream;
		goto error;
	}
	m_writer = stream;
	if (!m_writer->Open(m_cachePath, m_newCache ? BE_PGDN_MP4_WRITER_PERM_NEW : BE_PGDN_MP4_WRITER_PERM,
			(const BeStreamOption *)m_writerOption)) {
		beLog(BE_PGDN_MP4_LOG_ERROR, "[BECore] \x1b[31mDestWrite Stream[%s] open fail!\n\x1b[0m", m_cachePath);
		goto error;
	}
	stream = (BeRandomAccessStream *)beStreamCreate(m_cachePath);
	if (stream == 0 || (stream->GetCapabilities() & BE_STREAM_RANDOM_ACCESS) == 0) {
		beLog(BE_PGDN_MP4_LOG_ERROR,
			"[BECore] \x1b[31mDestRead Stream[0x%08x/%s] is NULL or doesn't support RANDOMACCESS!\n\x1b[0m",
			stream, m_cachePath);
		if (stream != 0)
			delete stream;
		goto error;
	}
	m_reader = stream;
	if (!m_reader->Open(m_cachePath, BE_STREAM_PERM_READ, (const BeStreamOption *)m_readerOption)) {
		beLog(BE_PGDN_MP4_LOG_ERROR, "[BECore] \x1b[31mDestRead Stream[%s] open fail!\n\x1b[0m", m_cachePath);
		goto error;
	}
	m_totalSize = m_source->GetSize();
	m_downloadedSize = m_reader->GetSize();
	if (m_writer->GetSize() > 0) {
		position = m_writer->GetSize();
		if ((SceUInt64)m_downloadedSize >= m_totalSize) {
			m_source->Close();
			m_writer->Close();
		} else {
			if (m_source->Seek(position, BE_STREAM_SEEK_SET) != position)
				goto error;
			if (m_writer->Seek(0, BE_STREAM_SEEK_END) != position)
				goto error;
			if (m_reader->Seek(0, BE_STREAM_SEEK_END) != position)
				goto error;
		}
	}
	beLog(BE_PGDN_MP4_LOG_INFO, "[BECore] Downloaded Size=%llu, Total Size=%llu\n", m_downloadedSize, m_totalSize);
	if (m_listener != 0) {
		m_listener->OnOpen();
		m_listener->SetTotalSize(m_totalSize);
		m_listener->SetDownloadedSize(m_downloadedSize);
	}
	m_opened = true;
	m_perm = perm;
	m_openMode = perm | BE_STREAM_RANDOM_ACCESS;
	m_capabilities = perm | BE_STREAM_RANDOM_ACCESS;
	m_capabilities = perm | BE_STREAM_RANDOM_ACCESS | m_reader->GetCapabilities();
	g_beOsClib.strncpy(m_url, url, sizeof(m_url));
	m_thread = beOsThreadCreate("SceBePgdnMp4Thread", DownloadThreadEntry, this, m_threadStackSize);
	if (m_thread < 0) {
		beOsMutexUnlock(m_mutex);
		Close();
		return false;
	}
	beOsSetThreadPriority(m_thread, m_threadPriority);
	beOsMutexUnlock(m_mutex);
	beLog(BE_PGDN_MP4_LOG_INFO, "[BECore] open() end?\n");
	return true;

error:
	ClearOption();
	CloseStreams();
	beOsMutexUnlock(m_mutex);
	return false;
}

bool BePgdnMp4Stream::IsOpen()
{
	if (m_opened)
		return m_reader->IsOpen();
	return false;
}

SceInt64 BePgdnMp4Stream::Read(void *buffer, SceUInt32 size)
{
	SceInt64 ret;

	if (!m_opened)
		return -1;
	beOsMutexLock(m_mutex);
	if (m_writer->IsAvailable())
		m_writer->Flush();
	ret = m_reader->Read(buffer, size);
	beOsMutexUnlock(m_mutex);
	return ret;
}

SceInt64 BePgdnMp4Stream::ReadAt(void *buffer, SceUInt32 size, SceInt64 offset)
{
	SceInt64 ret;

	if (!m_opened)
		return -1;
	beOsMutexLock(m_mutex);
	if (m_writer->IsAvailable())
		m_writer->Flush();
	ret = m_reader->ReadAt(buffer, size, offset);
	beOsMutexUnlock(m_mutex);
	if (ret == (int)size)
		return ret;
	return 0;
}

SceInt64 BePgdnMp4Stream::GetSize()
{
	if (m_opened)
		return m_totalSize;
	return -1;
}

SceInt64 BePgdnMp4Stream::GetPosition()
{
	SceInt64 ret;

	if (!m_opened)
		return -1;
	beOsMutexLock(m_mutex);
	ret = m_reader->GetPosition();
	beOsMutexUnlock(m_mutex);
	return ret;
}

SceInt64 BePgdnMp4Stream::Seek(SceInt64 offset, int whence)
{
	SceInt64 ret;

	if (!m_opened)
		return -1;
	beOsMutexLock(m_mutex);
	switch (whence) {
	case BE_STREAM_SEEK_SET:
		if (m_downloadedSize < offset) {
			beOsMutexUnlock(m_mutex);
			return -1;
		}
		break;
	case BE_STREAM_SEEK_CUR:
		if (m_downloadedSize < m_reader->GetPosition() + offset) {
			beOsMutexUnlock(m_mutex);
			return -1;
		}
		break;
	case BE_STREAM_SEEK_END:
		if ((SceUInt64)m_downloadedSize < m_totalSize) {
			offset = m_totalSize - offset;
			if (m_downloadedSize < offset) {
				beOsMutexUnlock(m_mutex);
				return -1;
			}
			whence = BE_STREAM_SEEK_SET;
		}
		break;
	}
	ret = m_reader->Seek(offset, whence);
	beOsMutexUnlock(m_mutex);
	return ret;
}

BePgdnMp4Stream *BePgdnMp4Stream::Create(const char *url)
{
	if (g_beOsClib.strncmp(url, BE_PGDN_MP4_SCHEME, g_beOsClib.strlen(BE_PGDN_MP4_SCHEME)) != 0)
		return 0;
	return new BePgdnMp4Stream();
}

void BePgdnMp4Stream::DownloadThread()
{
	char *buffer;
	int readSize;
	SceInt64 written;

	buffer = new char[BE_PGDN_MP4_COPY_SIZE];
	while (m_opened) {
		if (!m_source->IsAvailable() || !m_writer->IsAvailable()) {
			beOsSleepUs(10000);
			continue;
		}
		if (m_listener != 0)
			m_listener->OnReadBegin();
		readSize = m_source->Read(buffer, BE_PGDN_MP4_COPY_SIZE);
		if (readSize > 0) {
			beOsMutexLock(m_mutex);
			written = m_writer->Write(buffer, readSize);
			if (written > 0) {
				m_downloadedSize += written;
				if (written != readSize)
					m_source->Seek(written - readSize, BE_STREAM_SEEK_CUR);
			}
			beOsMutexUnlock(m_mutex);
		}
		if (m_listener != 0) {
			m_listener->OnReadEnd(readSize > 0 ? readSize : 0);
			m_listener->SetDownloadedSize(m_downloadedSize);
		}
		if (m_totalSize <= (SceUInt64)m_downloadedSize) {
			m_source->Close();
			m_writer->Close();
		}
		if (readSize <= 0)
			beOsSleepUs(1000);
	}
	delete[] buffer;
}

int BePgdnMp4Stream::DownloadThreadEntry(SceSize argSize, void *argBlock)
{
	(*(BePgdnMp4Stream **)argBlock)->DownloadThread();
	return sceKernelExitThread(0);
}
