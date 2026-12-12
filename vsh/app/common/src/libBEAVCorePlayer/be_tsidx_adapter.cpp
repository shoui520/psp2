#include <scetypes.h>
#include <kernel/threadmgr.h>
#include "be_os.h"
#include "be_tsidx_adapter.h"

BeTsIdxAdapter::BeTsIdxAdapter()
{
	m_reader = 0;
	m_writer = 0;
	m_thread = 0;
	m_open = false;
	m_indexing = false;
	m_indexedSize = 0;
	m_size = 0;
	m_capabilities = BE_TSIDX_ADAPTER_CAPABILITIES;
	m_mutex = beOsMutexCreate();
}

void BeTsIdxAdapter::Close()
{
	if (m_thread) {
		m_indexing = false;
		beOsThreadJoin(m_thread);
		m_thread = 0;
	}
	beOsMutexLock(m_mutex);
	if (m_reader) {
		m_reader->Close();
		if (m_reader == m_writer)
			m_writer = 0;
		delete m_reader;
		m_reader = 0;
	}
	if (m_writer) {
		m_writer->Close();
		delete m_writer;
		m_writer = 0;
	}
	if (m_source) {
		m_source->Close();
		delete m_source;
		m_source = 0;
	}
	if (m_buffer) {
		delete[] m_buffer;
		m_buffer = 0;
	}
	m_option.Clear();
	m_indexedSize = 0;
	m_open = false;
	m_size = 0;
	beOsMutexUnlock(m_mutex);
}

BeTsIdxAdapter::~BeTsIdxAdapter()
{
	Close();
	beOsMutexDelete(m_mutex);
}

bool BeTsIdxAdapter::Open(const char *url, int perm, const BeStreamOption *option)
{
	const BeTsIdxAdapterOption *adapterOption = (const BeTsIdxAdapterOption *)option;
	char indexUrl[BE_TSIDX_ADAPTER_URL_SIZE];
	BeTsIdxSource source;
	BeStreamSource writerSource;
	const char *sourceUrl;
	const BeTsIdxSource *indexSource;
	BeStream *stream;
	const BeStreamOption *sourceOption;
	int sourceOptionSize;
	int mode;

	if (m_open || adapterOption == 0 ||
	    g_beClibStrncmp(url, BE_TSIDX_ADAPTER_SCHEME, g_beClibStrlen(BE_TSIDX_ADAPTER_SCHEME)) != 0 ||
	    (perm & BE_STREAM_PERM_WRITE) != 0)
		return false;
	char writerUrl[BE_TSIDX_ADAPTER_URL_SIZE] = BE_TSIDX_ADAPTER_WRITER_URL;
	sourceUrl = url + g_beClibStrlen(BE_TSIDX_ADAPTER_SCHEME);
	m_option.Clear();
	if (adapterOption->streamOption == 0) {
		m_option.Clear();
		return false;
	}
	m_option.streamOption = adapterOption->streamOption;
	m_option.minIndexed = adapterOption->minIndexed;
	m_option.packetSize = adapterOption->packetSize;
	m_option.readSize = adapterOption->readSize;
	m_option.newIndex = adapterOption->newIndex;
	m_option.threadPriority = adapterOption->threadPriority;
	m_option.indexSource = adapterOption->indexSource;
	m_option.reuseIndex = adapterOption->reuseIndex;
	indexSource = m_option.indexSource;
	source.url[0] = '\0';
	source.option = 0;
	source.optionSize = 0;
	if (indexSource == 0) {
		indexSource = &source;
		g_beClibSnprintf(source.url, sizeof(source.url), "%s", sourceUrl);
		source.option = m_option.streamOption->sourceOption;
		source.optionSize = m_option.streamOption->sourceOptionSize;
		m_option.indexSource = &source;
	}
	g_beClibSnprintf(indexUrl, sizeof(indexUrl), BE_TSIDX_SCHEME "%s", indexSource->url);
	m_buffer = new char[m_option.readSize];

	beOsMutexLock(m_mutex);
	stream = beStreamCreate(sourceUrl);
	if (stream == 0 || (stream->GetCapabilities() & BE_STREAM_RANDOM_ACCESS) == 0) {
		delete stream;
		delete[] m_buffer;
		m_buffer = 0;
		m_option.Clear();
		beOsMutexUnlock(m_mutex);
		return false;
	}
	m_source = static_cast<BeRandomAccessStream *>(stream);
	if (!m_source->Open(sourceUrl, perm, m_option.streamOption->sourceOption)) {
		delete[] m_buffer;
		m_buffer = 0;
		delete m_source;
		m_source = 0;
		m_option.Clear();
		beOsMutexUnlock(m_mutex);
		return false;
	}
	sourceOption = m_option.streamOption->sourceOption;
	sourceOptionSize = m_option.streamOption->sourceOptionSize;

	m_reader = new BeTsIdxStream();
	if (m_reader == 0) {
		delete[] m_buffer;
		m_buffer = 0;
		delete m_source;
		m_source = 0;
		m_option.Clear();
		beOsMutexUnlock(m_mutex);
		return false;
	}
	if (m_option.reuseIndex) {
		BeTsIdxStreamOption *streamOption = m_option.streamOption;
		bool indexOnly = streamOption->indexOnly;
		bool positioned = streamOption->positioned;

		streamOption->sourceOption = m_option.indexSource->option;
		streamOption->sourceOptionSize = m_option.indexSource->optionSize;
		streamOption->positioned = true;
		streamOption->indexOnly = true;
		mode = m_option.newIndex ? BE_TSIDX_ADAPTER_READER_PERM_NEW : BE_TSIDX_ADAPTER_READER_PERM;
		if (m_reader->Open(indexUrl, mode, (const BeStreamOption *)streamOption) == true &&
		    m_reader->IsSeekable() == true)
			m_writer = m_reader;
		else
			m_reader->Close();
		m_option.streamOption->indexOnly = indexOnly;
		m_option.streamOption->positioned = positioned;
	}
	if (m_writer != m_reader) {
		m_writer = new BeTsIdxStream();
		mode = m_option.newIndex ? BE_TSIDX_ADAPTER_WRITER_PERM_NEW : BE_TSIDX_ADAPTER_WRITER_PERM;
		writerSource.url[0] = '\0';
		writerSource.perm = BE_STREAM_PERM_READ;
		writerSource.option = m_option.streamOption->sourceOption;
		g_beClibSnprintf(writerSource.url, sizeof(writerSource.url), "%s", m_option.indexSource->url);
		m_option.streamOption->sourceOption = (const BeStreamOption *)&writerSource;
		m_option.streamOption->sourceOptionSize = sizeof(writerSource);
		if (m_writer == 0 ||
		    !m_writer->Open(writerUrl, mode, (const BeStreamOption *)m_option.streamOption)) {
			delete[] m_buffer;
			m_buffer = 0;
			delete m_source;
			m_source = 0;
			if (m_writer) {
				delete m_writer;
				m_writer = 0;
			}
			m_option.Clear();
			beOsMutexUnlock(m_mutex);
			return false;
		}
	}
	if (!m_reader->IsAvailable()) {
		m_option.streamOption->sourceOption = m_option.indexSource->option;
		m_option.streamOption->sourceOptionSize = m_option.indexSource->optionSize;
		if (m_reader == 0 ||
		    !m_reader->Open(indexUrl, BE_STREAM_PERM_READ, (const BeStreamOption *)m_option.streamOption)) {
			delete[] m_buffer;
			m_buffer = 0;
			delete m_source;
			m_source = 0;
			if (m_writer) {
				delete m_writer;
				m_writer = 0;
			}
			if (m_reader) {
				delete m_reader;
				m_reader = 0;
			}
			m_option.Clear();
			beOsMutexUnlock(m_mutex);
			return false;
		}
	}
	m_option.streamOption->sourceOption = sourceOption;
	m_option.streamOption->sourceOptionSize = sourceOptionSize;

	m_indexedSize = 0;
	m_size = m_source->GetSize();
	if (m_reader->GetSize() > 0) {
		m_writer->IsInSync(m_source);
		m_indexedSize = m_source->GetPosition();
	}
	m_writer->SetEndOffset(m_source->GetSize());
	m_reader->LoadIndex();
	g_beClibStrncpy(m_url, url, BE_STREAM_URL_SIZE);
	m_open = true;
	perm |= BE_STREAM_RANDOM_ACCESS;
	m_openMode = perm;
	m_capabilities = perm;
	m_indexing = true;
	m_capabilities = perm | m_reader->GetCapabilities();
	m_thread = beOsThreadCreate(BE_TSIDX_ADAPTER_THREAD_NAME, IndexThreadEntry, this,
				    BE_TSIDX_ADAPTER_STACK_SIZE);
	if (m_thread < 0) {
		beOsMutexUnlock(m_mutex);
		Close();
		return false;
	}
	beOsSetThreadPriority(m_thread, m_option.threadPriority);
	beOsMutexUnlock(m_mutex);
	return true;
}

bool BeTsIdxAdapter::IsOpen()
{
	if (!m_open)
		return false;
	return m_reader->IsOpen();
}

SceInt64 BeTsIdxAdapter::Read(void *buffer, SceUInt32 size)
{
	SceInt64 position;
	SceInt64 indexed;
	SceInt64 result;

	if (!m_open)
		return -1;
	beOsMutexLock(m_mutex);
	position = m_reader->GetPosition();
	indexed = m_indexedSize;
	if (position == 0 && indexed < m_option.minIndexed && indexed != m_size) {
		beOsMutexUnlock(m_mutex);
		return -1;
	}
	if (position + (int)size > indexed && (int)indexed - (int)position <= 0) {
		beOsMutexUnlock(m_mutex);
		return -1;
	}
	result = m_reader->Read(buffer, size);
	beOsMutexUnlock(m_mutex);
	return result;
}

SceInt64 BeTsIdxAdapter::Write(const void *buffer, SceUInt32 size)
{
	return -1;
}

SceInt64 BeTsIdxAdapter::GetSize()
{
	if (!m_open)
		return -1;
	return m_size;
}

SceInt64 BeTsIdxAdapter::GetPosition()
{
	if (!m_open)
		return -1;
	return m_reader->GetPosition();
}

bool BeTsIdxAdapter::IsAvailable()
{
	return m_open;
}

int BeTsIdxAdapter::Flush()
{
	if (!m_open)
		return 0;
	return m_reader->Flush();
}

SceInt64 BeTsIdxAdapter::Seek(SceInt64 offset, int whence)
{
	SceInt64 failed;
	int result;

	beOsMutexLock(m_mutex);
	if (!m_open) {
		beOsMutexUnlock(m_mutex);
		return -1;
	}
	failed = -1;
	switch (whence) {
	case BE_STREAM_SEEK_SET:
		if (m_indexedSize < offset) {
			beOsMutexUnlock(m_mutex);
			return failed;
		}
		break;
	case BE_STREAM_SEEK_CUR:
		if (m_indexedSize < m_reader->GetPosition() + offset) {
			beOsMutexUnlock(m_mutex);
			return failed;
		}
		break;
	case BE_STREAM_SEEK_END:
		if (m_indexedSize < m_size) {
			beOsMutexUnlock(m_mutex);
			return failed;
		}
		break;
	}
	result = m_reader->Seek(offset, whence);
	beOsMutexUnlock(m_mutex);
	return result;
}

bool BeTsIdxAdapter::IsTsIdxAdapterUrl(const char *url)
{
	return g_beClibStrncmp(url, BE_TSIDX_ADAPTER_SCHEME, g_beClibStrlen(BE_TSIDX_ADAPTER_SCHEME)) == 0;
}

BeStream *BeTsIdxAdapter::Create(const char *url)
{
	if (g_beClibStrncmp(url, BE_TSIDX_ADAPTER_SCHEME, g_beClibStrlen(BE_TSIDX_ADAPTER_SCHEME)) != 0)
		return 0;
	return new BeTsIdxAdapter();
}

void BeTsIdxAdapter::IndexThread()
{
	int size;
	int packetSize;
	int total;
	int idle;
	SceInt64 result;
	SceInt64 written;

	while (m_indexing) {
		if (m_source->IsAvailable() && m_writer->IsAvailable()) {
			size = m_option.readSize;
			packetSize = m_option.packetSize;
			if (packetSize > 0)
				size -= size % packetSize;
			if (!m_indexing)
				return;
			total = 0;
			idle = 0;
			do {
				result = m_source->Read(m_buffer + total, size);
				if (result > 0)
					total += result;
				if (packetSize == 0 || result < 0 ||
				    (total % packetSize == 0 && total != 0))
					break;
				if (result != 0) {
					size = packetSize - total % packetSize;
					idle = 0;
				} else {
					if (++idle > BE_TSIDX_ADAPTER_READ_RETRIES)
						break;
					beOsSleepUs(1000);
				}
			} while (m_indexing);
			if (!m_indexing)
				return;
			if (result > 0) {
				beOsMutexLock(m_mutex);
				if (m_writer == m_reader)
					written = m_writer->WriteAt(m_buffer, total, m_indexedSize);
				else
					written = m_writer->Write(m_buffer, total);
				if (written != total) {
					m_source->Close();
					if (m_reader != m_writer)
						m_writer->Close();
				}
				if (written > 0)
					m_indexedSize += written;
				m_reader->LoadIndex();
				beOsMutexUnlock(m_mutex);
			}
			if (result <= 0 && total > 0) {
				beOsMutexLock(m_mutex);
				if (m_source->IsAvailable()) {
					m_source->Seek(-total, BE_STREAM_SEEK_CUR);
					if (m_reader != m_writer)
						m_writer->Seek(m_source->GetPosition(), BE_STREAM_SEEK_SET);
				}
				beOsMutexUnlock(m_mutex);
			}
			if (m_size <= m_indexedSize) {
				m_source->Close();
				if (m_reader != m_writer)
					m_writer->Close();
				beOsMutexLock(m_mutex);
				m_reader->LoadIndex();
				beOsMutexUnlock(m_mutex);
			}
			if (result == 0)
				beOsSleepUs(1000);
		} else {
			beOsSleepUs(10000);
		}
	}
}

int BeTsIdxAdapter::IndexThreadEntry(SceSize argSize, void *argBlock)
{
	(*(BeTsIdxAdapter **)argBlock)->IndexThread();
	return sceKernelExitThread(0);
}
