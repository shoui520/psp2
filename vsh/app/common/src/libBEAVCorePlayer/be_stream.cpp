/*
 * BECore's stream base classes.
 */
#include "be_os.h"
#include "be_stream.h"
#include "be_file.h"
#include "be_property.h"
#include "be_object_manager.h"

BeStream::BeStream()
{
	m_capabilities = 0;
	g_beClibMemset(m_url, 0, sizeof(m_url));
}

BeStream::~BeStream()
{
}

BeRandomAccessStream::BeRandomAccessStream()
{
	m_capabilities |= BE_STREAM_RANDOM_ACCESS;
}

#define BE_STREAM_REGISTRY_KIND 1001000

class BeStreamRegistry : public BeNamedObject {
public:
	BeStreamRegistry();
	virtual ~BeStreamRegistry();
	static int GetVersion() { return 1; }
	static bool IsKindOf(int kind) { return kind == BE_STREAM_REGISTRY_KIND; }
	virtual bool GetInterface(BeInterface *iface)
	{
		if (!this || !iface)
			return false;
		iface->object = this;
		iface->kind = BE_STREAM_REGISTRY_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	bool Register(BeStreamCreator creator);
	bool Unregister(BeStreamCreator creator);
	BeStream *Create(const char *url);
	int Count() { return m_creators.Count(); }

private:
	int m_kind;
	BeArray<BeStreamCreator> m_creators;
};

BeStreamRegistry *g_beStreamRegistry;
SceUChar8 g_beStreamRegistryIsShared;

bool BeStreamRegistry::Register(BeStreamCreator creator)
{
	if (!creator)
		return false;
	int index = -1;
	m_creators.Lock();
	if (m_creators.IsInitialized() && creator) {
		int count = m_creators.Count();
		for (int i = 0; i < count; ++i) {
			if (m_creators.m_items[i] == creator) {
				index = i;
				break;
			}
		}
	}
	m_creators.Unlock();
	return index == -1 && m_creators.Add(creator);
}

BeStreamRegistry::BeStreamRegistry()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	m_kind = BE_STREAM_REGISTRY_KIND;
	m_creators.Init(BE_ARRAY_DEFAULT_GROWTH, 0);
	if (g_beObjectManager)
		g_beObjectManager->Register(m_kind, this);
}

bool beStreamInit()
{
	if (g_beObjectManager) {
		g_beStreamRegistry = static_cast<BeStreamRegistry *>(g_beObjectManager->Find(BE_STREAM_REGISTRY_KIND));
		if (!g_beStreamRegistry) {
			g_beStreamRegistry = new BeStreamRegistry;
			g_beStreamRegistry->Register(BeFileStream::Create);
		}
		if (g_beStreamRegistry)
			g_beStreamRegistryIsShared = g_beObjectManagerIsHost;
	} else if (!g_beStreamRegistry) {
		g_beStreamRegistry = new BeStreamRegistry;
		if (g_beStreamRegistry) {
			g_beStreamRegistryIsShared = 0;
			g_beStreamRegistry->Register(BeFileStream::Create);
		}
	}
	return g_beStreamRegistry != 0;
}

bool beStreamTerm()
{
	if (g_beObjectManager && g_beObjectManagerIsHost) {
		g_beStreamRegistry = 0;
	} else if (g_beStreamRegistry && !g_beStreamRegistryIsShared) {
		delete g_beStreamRegistry;
		g_beStreamRegistry = 0;
	} else {
		g_beStreamRegistry = 0;
	}
	g_beStreamRegistryIsShared = 0;
	return true;
}

BeStream *BeStreamRegistry::Create(const char *url)
{
	BeStream *stream = 0;
	int count = m_creators.Count();

	for (int i = 0; i < count; ++i) {
		BeStreamCreator creator = m_creators.Get(i);
		if (creator) {
			stream = creator(url);
			if (stream)
				break;
		}
	}
	return stream;
}

BeStream *beStreamCreate(const char *url)
{
	return g_beStreamRegistry ? g_beStreamRegistry->Create(url) : 0;
}

bool beStreamRegister(BeStreamCreator creator)
{
	if (!g_beStreamRegistry)
		beStreamInit();
	if (g_beStreamRegistry)
		return g_beStreamRegistry->Register(creator);
	return false;
}

bool BeStreamRegistry::Unregister(BeStreamCreator creator)
{
	if (!creator)
		return false;
	return m_creators.Remove(creator, false);
}

bool beStreamUnregister(BeStreamCreator creator)
{
	if (!g_beStreamRegistry)
		return false;
	bool removed = g_beStreamRegistry->Unregister(creator);
	if (removed && g_beStreamRegistry && !g_beStreamRegistry->Count() && !g_beObjectManager)
		beStreamTerm();
	return removed;
}

BeStreamRegistry::~BeStreamRegistry()
{
	if (g_beObjectManager)
		g_beObjectManager->Unregister(m_kind);
	m_creators.Term(true);
}

BeFileStream::BeFileStream()
{
	m_capabilities |= BE_STREAM_PERM_READ | BE_STREAM_PERM_WRITE | BE_STREAM_PERM_APPEND;
	m_file = -1;
	m_size = 0;
	m_position = 0;
	m_mutex = beOsMutexCreate();
}

void BeFileStream::Close()
{
	if (m_file != -1) {
		beOsMutexLock(m_mutex);
		beFileClose(m_file);
		m_file = -1;
		beOsMutexUnlock(m_mutex);
	}
}

BeFileStream::~BeFileStream()
{
	Close();
	beOsMutexDelete(m_mutex);
}

bool BeFileStream::Open(const char *url, int perm, const BeStreamOption *option)
{
	int flags;
	switch (perm & ~BE_STREAM_PERM_TRUNCATE) {
	case 0:
		return false;
	case BE_STREAM_PERM_READ:
		flags = 0;
		break;
	case BE_STREAM_PERM_WRITE:
		flags = BE_FILE_CREATE | BE_FILE_WRITE;
		break;
	case BE_STREAM_PERM_READ | BE_STREAM_PERM_WRITE:
		flags = BE_FILE_CREATE | BE_FILE_READ_WRITE;
		break;
	case BE_STREAM_PERM_READ | BE_STREAM_PERM_WRITE | BE_STREAM_PERM_APPEND:
		flags = BE_FILE_CREATE | BE_FILE_APPEND;
		break;
	default:
		return false;
	}
	if (perm & BE_STREAM_PERM_TRUNCATE)
		flags |= BE_FILE_TRUNCATE;
	Close();
	beOsMutexLock(m_mutex);
	SceUID file = beFileOpen(url, flags);
	if (file < 0) {
		m_file = -1;
		beOsMutexUnlock(m_mutex);
		return false;
	}
	m_file = file;
	m_openMode = perm | BE_STREAM_RANDOM_ACCESS;
	g_beClibStrncpy(m_url, url, sizeof(m_url));
	m_position = 0;
	beOsMutexUnlock(m_mutex);
	GetSize();
	return true;
}

bool BeFileStream::IsOpen()
{
	GetSize();
	m_position = 0;
	return beFileSeek(m_file, 0, BE_FILE_SEEK_SET) == 0;
}

SceInt64 BeFileStream::Read(void *buffer, SceUInt32 size)
{
	beOsMutexLock(m_mutex);
	SceInt64 bytes = beFileRead(m_file, buffer, size);
	if (bytes >= 0)
		m_position += bytes;
	beOsMutexUnlock(m_mutex);
	return bytes;
}

SceInt64 BeFileStream::Write(const void *buffer, SceUInt32 size)
{
	beOsMutexLock(m_mutex);
	SceInt64 bytes = beFileWrite(m_file, buffer, size);
	if (bytes >= 0)
		m_position += bytes;
	beOsMutexUnlock(m_mutex);
	return bytes;
}

SceInt64 BeFileStream::GetSize()
{
	if (IsAvailable()) {
		beOsMutexLock(m_mutex);
		m_size = beFileGetSize(m_file);
		beOsMutexUnlock(m_mutex);
	}
	return m_size;
}

SceInt64 BeFileStream::GetPosition()
{
	if (beOsMutexTryLock(m_mutex) != 1)
		return m_position;
	SceInt64 position = beFileTell(m_file);
	if (position >= 0)
		m_position = position;
	beOsMutexUnlock(m_mutex);
	return position < 0 ? position : m_position;
}

SceInt64 BeFileStream::Seek(SceInt64 offset, int whence)
{
	beOsMutexLock(m_mutex);
	SceInt64 position = beFileSeek(m_file, offset, whence);
	if (position >= 0)
		m_position = position;
	beOsMutexUnlock(m_mutex);
	return position;
}

int BeFileStream::Flush()
{
	return (m_openMode & BE_STREAM_PERM_WRITE) && beFileSync(m_file);
}

SceInt64 BeFileStream::ReadAt(void *buffer, SceUInt32 size, SceInt64 offset)
{
	return m_file == -1 ? -1 : beFilePread(m_file, buffer, size, offset);
}

SceInt64 BeFileStream::WriteAt(const void *buffer, SceUInt32 size, SceInt64 offset)
{
	return m_file == -1 ? -1 : beFilePwrite(m_file, buffer, size, offset);
}

BeStream *BeFileStream::Create(const char *url)
{
	if (g_beClibStrncasecmp(url, "ux0:", 4) == 0 ||
	    g_beClibStrncasecmp(url, "host0:", 6) == 0 ||
	    g_beClibStrncasecmp(url, "app0:", 5) == 0 ||
	    g_beClibStrncasecmp(url, "addcont0:", 9) == 0 ||
	    g_beClibStrncasecmp(url, "addcont1:", 9) == 0 ||
	    g_beClibStrncasecmp(url, "savedata0:", 10) == 0 ||
	    g_beClibStrncasecmp(url, "savedata1:", 10) == 0 ||
	    g_beClibStrncasecmp(url, "photo0:", 7) == 0 ||
	    g_beClibStrncasecmp(url, "music0:", 7) == 0 ||
	    g_beClibStrncasecmp(url, "launch:", 7) == 0 ||
	    g_beClibStrncasecmp(url, "cache0:", 7) == 0)
		return new BeFileStream;
	return 0;
}

BeNullStream::BeNullStream()
{
	m_open = false;
	m_source = 0;
	m_capabilities |= BE_STREAM_PERM_READ | BE_STREAM_PERM_WRITE | BE_STREAM_PERM_APPEND;
}

void BeNullStream::Close()
{
	m_open = false;
	if (m_source) {
		delete m_source;
		m_source = 0;
	}
}

BeNullStream::~BeNullStream()
{
	Close();
}

bool BeNullStream::Open(const char *url, int perm, const BeStreamOption *option)
{
	const BeStreamSource *source = reinterpret_cast<const BeStreamSource *>(option);

	if (m_open)
		return false;
	if (g_beClibStrcmp(url, BE_NULL_STREAM_URL) != 0)
		return false;
	if (source && g_beClibStrlen(source->url)) {
		m_source = beStreamCreate(source->url);
		if (m_source && !m_source->Open(source->url, source->perm, source->option)) {
			delete m_source;
			m_source = 0;
		}
	}
	g_beClibStrncpy(m_url, url, BE_STREAM_URL_SIZE);
	m_openMode = perm;
	m_open = true;
	m_position = 0;
	return true;
}

bool BeNullStream::IsOpen()
{
	if (m_source)
		m_source->IsOpen();
	return m_open;
}

SceInt64 BeNullStream::Read(void *buffer, SceUInt32 size)
{
	SceInt64 count = static_cast<int>(size);

	if (m_source && (m_source->GetOpenMode() & BE_STREAM_PERM_READ))
		count = m_source->Read(buffer, size);
	if (count > 0)
		m_position += count;
	return count;
}

SceInt64 BeNullStream::Write(const void *buffer, SceUInt32 size)
{
	SceInt64 count = static_cast<int>(size);

	if (m_source && (m_source->GetOpenMode() & BE_STREAM_PERM_WRITE))
		count = m_source->Write(buffer, size);
	if (count > 0)
		m_position += count;
	return count;
}

SceInt64 BeNullStream::GetSize()
{
	if (m_source)
		return m_source->GetSize();
	return m_position;
}

SceInt64 BeNullStream::GetPosition()
{
	return m_position;
}

SceInt64 BeNullStream::Seek(SceInt64 offset, int whence)
{
	if (m_source && (m_source->GetCapabilities() & BE_STREAM_RANDOM_ACCESS)) {
		m_position = static_cast<BeRandomAccessStream *>(m_source)->Seek(offset, whence);
	} else {
		switch (whence) {
		case BE_STREAM_SEEK_SET:
			m_position = offset;
			break;
		case BE_STREAM_SEEK_CUR:
		case BE_STREAM_SEEK_END:
			m_position += offset;
			break;
		}
	}
	return m_position;
}

bool BeNullStream::IsAvailable()
{
	return m_open;
}

int BeNullStream::Flush()
{
	if (m_source && (m_source->GetOpenMode() & BE_STREAM_PERM_WRITE))
		return m_source->Flush();
	return 0;
}

int BeNullStream::Sync()
{
	if (m_source)
		return m_source->Sync();
	return 0;
}

bool BeNullStream::IsSeekable()
{
	if (m_source && (m_source->GetCapabilities() & BE_STREAM_RANDOM_ACCESS))
		return static_cast<BeRandomAccessStream *>(m_source)->IsSeekable();
	return false;
}

SceInt64 BeNullStream::ReadAt(void *buffer, SceUInt32 size, SceInt64 offset)
{
	if (IsSeekable())
		return static_cast<BeRandomAccessStream *>(m_source)->ReadAt(buffer, size, offset);
	return -1;
}

SceInt64 BeNullStream::WriteAt(const void *buffer, SceUInt32 size, SceInt64 offset)
{
	if (IsSeekable())
		return static_cast<BeRandomAccessStream *>(m_source)->WriteAt(buffer, size, offset);
	return -1;
}

BeStream *BeNullStream::Create(const char *url)
{
	if (g_beClibStrcmp(url, BE_NULL_STREAM_URL) == 0)
		return new BeNullStream;
	return 0;
}
