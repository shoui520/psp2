/*
 * What the handler hands the background copy service and reads back from it: the objects a
 * paused copy or export leaves behind, an item's state and the call's result. Each block starts
 * with HOST_AVCH_BGCOPY_DATA_MAGIC and goes out in pieces of at most 64 KiB.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/vector>
#include "avch_internal.h"
#include "avch_mtp_client_manager.h"

/* the largest piece the background copy service takes at once */
#define HOST_AVCH_BGCOPY_DATA_CHUNK	0x10000

static const SceUInt32 s_bgCopyDataMagic = HOST_AVCH_BGCOPY_DATA_MAGIC;

int HostAvchHostConnection::writeResume(const HostAvchBgCopyResume *resume)
{
	int count;

	if (resume->m_type == HOST_AVCH_BGCOPY_RESUME_COPY)
		count = resume->m_copyOhfis->size();
	else
		count = resume->m_exportOhfis->size();

	SceUInt32 size = count * sizeof(SceUInt64) + 16;
	HostAvchSerialBuffer data;

	if (size != 0)
		data.reserve(size);
	data.resize(size);
	sce_paf_memcpy(&data.at(0), &s_bgCopyDataMagic, sizeof(s_bgCopyDataMagic));
	sce_paf_memcpy(&data.at(4), &resume->m_type, sizeof(resume->m_type));
	sce_paf_memcpy(&data.at(8), &resume->m_contentType, sizeof(resume->m_contentType));
	sce_paf_memcpy(&data.at(12), &count, sizeof(count));

	SceUInt32 offset = 16;

	if (resume->m_type == HOST_AVCH_BGCOPY_RESUME_COPY) {
		for (int i = 0; i < count; i++) {
			sce_paf_memcpy(&data.at(offset), &resume->m_copyOhfis->at(i), sizeof(SceUInt64));
			offset += sizeof(SceUInt64);
		}
	} else {
		for (int i = 0; i < count; i++) {
			sce_paf_memcpy(&data.at(offset), &resume->m_exportOhfis->at(i),
				       sizeof(SceUInt64));
			offset += sizeof(SceUInt64);
		}
	}

	int written;

	for (SceUInt32 pos = 0; pos < offset; pos += written) {
		SceUInt32 chunk = HOST_AVCH_BGCOPY_DATA_CHUNK;

		if (pos >= offset)
			chunk = offset - pos;
		if (offset < chunk)
			chunk = offset;
		written = m_mtpClientManager->BgCopyWriteData(&data.at(pos), chunk,
							      HOST_AVCH_BGCOPY_DATA_RESUME);
		if (written < 0)
			break;
	}
	return 0;
}

int HostAvchHostConnection::writeItem(const paf::common::SharedPtr<HostAvchItem> &item)
{
	HostAvchSerialBuffer data;

	data.reserve(5);
	data.resize(5);
	sce_paf_memcpy(&data.at(0), &s_bgCopyDataMagic, sizeof(s_bgCopyDataMagic));

	SceUInt32 size;
	SceUInt8 present;

	if (item.get() == NULL) {
		present = 0;
		sce_paf_memcpy(&data.at(4), &present, sizeof(present));
		size = 5;
	} else {
		present = 1;
		sce_paf_memcpy(&data.at(4), &present, sizeof(present));
		size = item->Serialize(&data, 5);
	}

	int ret = 0;

	for (SceUInt32 pos = 0; pos < size; pos += ret) {
		SceUInt32 chunk = HOST_AVCH_BGCOPY_DATA_CHUNK;

		if (pos >= size)
			chunk = size - pos;
		if (size < chunk)
			chunk = size;
		ret = m_mtpClientManager->BgCopyWriteData(&data.at(pos), chunk,
							  HOST_AVCH_BGCOPY_DATA_OBJECT);
		if (ret < 0)
			break;
	}
	return ret;
}

int HostAvchHostConnection::writeResult(bool done, int result)
{
	HostAvchSerialBuffer data;

	data.reserve(9);
	data.resize(9);
	sce_paf_memcpy(&data.at(0), &s_bgCopyDataMagic, sizeof(s_bgCopyDataMagic));
	sce_paf_memcpy(&data.at(4), &done, sizeof(done));
	sce_paf_memcpy(&data.at(5), &result, sizeof(result));
	return m_mtpClientManager->BgCopyWriteData(&data.at(0), 9, HOST_AVCH_BGCOPY_DATA_RESULT);
}

int HostAvchHostConnection::writeObject(const HostAvchSerializable *object)
{
	HostAvchSerialBuffer data;

	data.reserve(4);
	data.resize(4);
	sce_paf_memcpy(&data.at(0), &s_bgCopyDataMagic, sizeof(s_bgCopyDataMagic));

	SceUInt32 size = object->Serialize(&data, 4);
	int ret = 0;

	for (SceUInt32 pos = 0; pos < size; pos += ret) {
		SceUInt32 chunk = HOST_AVCH_BGCOPY_DATA_CHUNK;

		if (pos + HOST_AVCH_BGCOPY_DATA_CHUNK >= size)
			chunk = size - pos;
		ret = m_mtpClientManager->BgCopyWriteData(&data.at(pos), chunk,
							  HOST_AVCH_BGCOPY_DATA_OBJECT);
		if (ret < 0)
			break;
	}
	return ret;
}

int HostAvchHostConnection::readData(HostAvchSerialBuffer *data, int channel)
{
	SceSize size = 0;
	int ret = m_mtpClientManager->BgCopyReadData(NULL, 0, 0, channel, &size);

	if (ret < 0)
		return ret;
	if (data->capacity() < size)
		data->reserve(size);
	data->resize(size);
	for (SceUInt32 pos = 0; pos < size; pos += ret) {
		SceUInt32 chunk = HOST_AVCH_BGCOPY_DATA_CHUNK;

		if (pos + HOST_AVCH_BGCOPY_DATA_CHUNK >= size)
			chunk = size - pos;
		ret = m_mtpClientManager->BgCopyReadData(&data->at(pos), pos, chunk, channel, NULL);
		if (ret < 0)
			break;
	}
	if (ret >= 0) {
		SceUInt32 magic = 0;

		sce_paf_memcpy(&magic, &data->at(0), sizeof(magic));
		if (magic != HOST_AVCH_BGCOPY_DATA_MAGIC)
			ret = SCE_AVCH_ERROR_INVALID_BG_COPY_DATA;
	}
	return ret;
}

int HostAvchHostConnection::readItem(const paf::common::SharedPtr<HostAvchItem> &item)
{
	HostAvchSerialBuffer data;
	int ret = readData(&data, HOST_AVCH_BGCOPY_DATA_OBJECT);

	if (ret < 0)
		return ret;

	SceUInt8 present = 0;

	sce_paf_memcpy(&present, &data.at(4), sizeof(present));
	if (present)
		item->Deserialize(data, 5);
	return 0;
}

int HostAvchHostConnection::readObject(HostAvchSerializable *object)
{
	HostAvchSerialBuffer data;
	int ret = readData(&data, HOST_AVCH_BGCOPY_DATA_OBJECT);

	if (ret < 0)
		return ret;
	object->Deserialize(data, 4);
	return 0;
}

int HostAvchHostConnection::readResume(HostAvchBgCopyResume *resume)
{
	HostAvchSerialBuffer data;
	int ret = readData(&data, HOST_AVCH_BGCOPY_DATA_RESUME);

	if (ret < 0)
		return ret;

	int count = 0;

	sce_paf_memcpy(&resume->m_type, &data.at(4), sizeof(resume->m_type));
	sce_paf_memcpy(&resume->m_contentType, &data.at(8), sizeof(resume->m_contentType));
	sce_paf_memcpy(&count, &data.at(12), sizeof(count));

	SceUInt32 offset = 16;

	if (resume->m_type == HOST_AVCH_BGCOPY_RESUME_COPY) {
		resume->m_copyOhfis = new paf::vector<SceUInt64>();
		if (resume->m_copyOhfis->capacity() < (SceUInt32)count)
			resume->m_copyOhfis->reserve(count);
		resume->m_copyOhfis->resize(count, 0);
		resume->m_copyOhfis->clear();
		for (int i = 0; i < count; i++) {
			SceUInt64 ohfi;

			sce_paf_memcpy(&ohfi, &data.at(offset), sizeof(ohfi));
			offset += sizeof(ohfi);
			resume->m_copyOhfis->push_back(ohfi);
		}
	} else {
		resume->m_exportOhfis = new paf::vector<SceUInt64>();
		if (resume->m_exportOhfis->capacity() < (SceUInt32)count)
			resume->m_exportOhfis->reserve(count);
		resume->m_exportOhfis->resize(count, 0);
		resume->m_exportOhfis->clear();
		for (int i = 0; i < count; i++) {
			SceUInt64 ohfi;

			sce_paf_memcpy(&ohfi, &data.at(offset), sizeof(ohfi));
			offset += sizeof(ohfi);
			resume->m_exportOhfis->push_back(ohfi);
		}
	}
	return 0;
}

int HostAvchHostConnection::readResult(bool *done, int *result)
{
	HostAvchSerialBuffer data;
	int ret = readData(&data, HOST_AVCH_BGCOPY_DATA_RESULT);

	if (ret < 0)
		return ret;
	sce_paf_memcpy(done, &data.at(4), sizeof(*done));
	sce_paf_memcpy(result, &data.at(5), sizeof(*result));
	return 0;
}

SceUInt32 HostAvchExportItem::Serialize(HostAvchSerialBuffer *buffer, SceUInt32 offset) const
{
	offset = HostAvchItem::Serialize(buffer, offset);

	SceUInt32 size = buffer->capacity() + 28;

	if (buffer->capacity() < size)
		buffer->reserve(size);
	buffer->resize(size);
	sce_paf_memcpy(&buffer->at(offset), &m_ohfi, sizeof(m_ohfi));
	sce_paf_memcpy(&buffer->at(offset + 8), &m_dstOhfi, sizeof(m_dstOhfi));
	sce_paf_memcpy(&buffer->at(offset + 16), &m_hostOhfi, sizeof(m_hostOhfi));
	offset = m_record.HostAvchContentRecord::Serialize(buffer, offset + 24);
	sce_paf_memcpy(&buffer->at(offset), &m_rootHandle, sizeof(m_rootHandle));
	return offset + 4;
}

SceUInt32 HostAvchExportItem::Deserialize(const HostAvchSerialBuffer &buffer, SceUInt32 offset)
{
	offset = HostAvchItem::Deserialize(buffer, offset);
	sce_paf_memcpy(&m_ohfi, &buffer.at(offset), sizeof(m_ohfi));
	sce_paf_memcpy(&m_dstOhfi, &buffer.at(offset + 8), sizeof(m_dstOhfi));
	sce_paf_memcpy(&m_hostOhfi, &buffer.at(offset + 16), sizeof(m_hostOhfi));
	offset = m_record.HostAvchContentRecord::Deserialize(buffer, offset + 24);
	sce_paf_memcpy(&m_rootHandle, &buffer.at(offset), sizeof(m_rootHandle));
	m_restored = true;
	return offset + 4;
}
