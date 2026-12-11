/*
 * SceAvContentHandler: a host object read as a file (the SceHostAvch exports at 0x8101EFB4). The
 * file name is ours.
 */
#include <kernel/iofilemgr.h>
#include "avch_internal.h"

/* 0 while the content handler is up */
static inline int checkInitialized(void)
{
	int ret = 0;

	if (g_avContentHandler == NULL)
		ret = SCE_AVCH_ERROR_NOT_INITIALIZED;
	return ret;
}

/* reads the object's size and times into impl->m_stat */
static inline int loadStat(HostAvchFileImpl *impl)
{
	HostAvchMetadataRequest request(impl->m_ohfi);

	request.m_propertyIds.push_back(HOST_AVCH_PROPERTY_CONTENT_SIZE);
	request.m_propertyIds.push_back(HOST_AVCH_PROPERTY_TIME_CREATED);
	request.m_propertyIds.push_back(HOST_AVCH_PROPERTY_TIME_MODIFIED);

	HostAvchPropertyList list;
	int ret = avchGetSpecifiedMetadata(request, &list);

	if (ret != SCE_OK)
		return ret;
	sce_paf_memset(&impl->m_stat, 0, sizeof(impl->m_stat));

	HostAvchPropertyValue value;

	if (list.Get(HOST_AVCH_PROPERTY_CONTENT_SIZE, &value) == SCE_OK)
		impl->m_stat.st_size = value.m_int64;
	if (list.Get(HOST_AVCH_PROPERTY_TIME_CREATED, &value) == SCE_OK)
		impl->m_stat.st_ctime = value.m_dateTime;
	if (list.Get(HOST_AVCH_PROPERTY_TIME_MODIFIED, &value) == SCE_OK)
		impl->m_stat.st_mtime = value.m_dateTime;
	return ret;
}

HostAvchFile::HostAvchFile()
{
	m_pimpl = new HostAvchFileImpl(NULL);
	m_allocator = NULL;
}

HostAvchFile::HostAvchFile(paf::memory::HeapAllocator *allocator)
{
	m_pimpl = new (allocator) HostAvchFileImpl(allocator);
	m_allocator = allocator;
}

HostAvchFile::~HostAvchFile()
{
	HostAvchFileImpl *impl = m_pimpl;

	if (impl != NULL) {
		if (m_allocator != NULL) {
			impl->~HostAvchFileImpl();
			delete impl;
			m_allocator = NULL;
		} else {
			delete impl;
		}
		m_pimpl = NULL;
	}
}

HostAvchFile::OpenArg::OpenArg()
{
	m_fileType = 0;
	m_ohfi = (SceUInt64)-1;
	m_readUnitSize = 0x10000;
}

int HostAvchFile::Open(SceUInt64 ohfi)
{
	HostAvchFileImpl *impl = m_pimpl;

	if (impl == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;

	int ret = checkInitialized();

	if (ret != SCE_OK)
		return ret;
	if (ohfi == (SceUInt64)-1)
		return SCE_AVCH_ERROR_INVALID_ARGUMENT;
	impl->m_ohfi = ohfi;
	impl->m_position = 0;
	loadStat(impl);
	g_avContentHandler->setAccessing(true);
	return ret;
}

int HostAvchFile::Open(const OpenArg *param)
{
	HostAvchFileImpl *impl = m_pimpl;

	if (impl == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	if (param == NULL)
		return SCE_AVCH_ERROR_INVALID_ARGUMENT;

	int ret = checkInitialized();

	if (ret != SCE_OK)
		return ret;

	SceUInt64 ohfi = param->m_ohfi;

	if (ohfi == (SceUInt64)-1)
		return SCE_AVCH_ERROR_INVALID_ARGUMENT;
	impl->m_ohfi = ohfi;
	impl->m_position = 0;
	loadStat(impl);
	g_avContentHandler->setAccessing(true);
	return ret;
}

int HostAvchFile::Close()
{
	HostAvchFileImpl *impl = m_pimpl;
	int ret = SCE_AVCH_ERROR_NOT_INITIALIZED;

	if (impl != NULL) {
		g_avContentHandler->setAccessing(false);
		impl->m_ohfi = (SceUInt64)-1;
		ret = SCE_OK;
		sce_paf_memset(&impl->m_stat, 0, sizeof(impl->m_stat));
	}
	return ret;
}

bool HostAvchFile::IsOpened() const
{
	HostAvchFileImpl *impl = m_pimpl;

	return impl != NULL ? impl->m_ohfi != (SceUInt64)-1 : SCE_AVCH_ERROR_NOT_INITIALIZED;
}

bool HostAvchFile::IsEof() const
{
	int ret = SCE_AVCH_ERROR_NOT_INITIALIZED;
	HostAvchFileImpl *impl = m_pimpl;

	if (impl != NULL)
		ret = impl->m_isEof;
	return ret;
}

int HostAvchFile::Abort()
{
	HostAvchFileImpl *impl = m_pimpl;
	int ret = SCE_AVCH_ERROR_NOT_INITIALIZED;

	if (impl != NULL)
		return SCE_AVCH_ERROR_NOT_SUPPORTED;
	return ret;
}

int HostAvchFile::Read(void *buf, SceSize nbyte)
{
	HostAvchFileImpl *impl = m_pimpl;

	if (impl == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;

	int ret = 0;
	int err;

	if (buf == NULL) {
		err = SCE_AVCH_ERROR_INVALID_ARGUMENT;
	} else {
		err = checkInitialized();
		if (err == SCE_OK) {
			if (avchGetHostSessionKind() != 1)
				return SCE_AVCH_ERROR_HOST_NOT_READY;

			HostAvchPartialContent content(impl->m_ohfi, buf, nbyte);

			content.m_offset = impl->m_position;
			err = g_avContentHandler->getPartialContent(&content);
			if (err == SCE_OK) {
				ret = content.m_received;
				impl->m_position += content.m_received;
			}
		}
	}
	if (err < 0)
		ret = err;
	return ret;
}

SceInt64 HostAvchFile::Seek(SceInt64 offset, int whence)
{
	HostAvchFileImpl *impl = m_pimpl;

	if (impl == NULL)
		return 0;
	switch (whence) {
	case SCE_SEEK_SET:
		impl->m_position = offset;
		return offset;
	case SCE_SEEK_CUR:
		return impl->m_position += offset;
	case SCE_SEEK_END:
		return impl->m_position = impl->m_stat.st_size + offset;
	}
	return impl->m_position;
}

int HostAvchFile::Getstat(paf::LocalFileStat *stat)
{
	HostAvchFileImpl *impl = m_pimpl;

	if (impl == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;

	int ret;

	if (stat == NULL)
		ret = SCE_AVCH_ERROR_INVALID_ARGUMENT;
	else
		ret = loadStat(impl);
	*stat = impl->m_stat;
	return ret;
}

SceInt64 HostAvchFile::GetFileSize() const
{
	HostAvchFileImpl *impl = m_pimpl;

	if (impl == NULL)
		return 0;
	return impl->m_stat.st_size;
}
