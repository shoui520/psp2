/*
 * SafeMemSettings (safe_mem_settings.h). The safe memory holds the size of what follows it, then
 * each setting: a header, its name and its value, both strings with their terminators.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <std/string.h>
#include <std/string>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <thread/thread.h>
#include "power_lock.h"
#include "safe_mem_settings.h"

using namespace paf;

extern "C" {
int sceAppMgrSaveSafeMemory(const void *data, SceSize size, SceOff offset);
int sceAppMgrLoadSafeMemory(void *data, SceSize size, SceOff offset);
}

/* the safe memory's size */
#define SAFE_MEM_SIZE	0x10000

/* what precedes a setting's name in the safe memory; the sizes have the terminators */
class SafeMemHeader {
public:
	int32_t type;
	uint32_t nameSize;
	uint32_t valueSize;
};

/* one save at a time */
static thread::Semaphore s_saveSemaphore("SceXuiSafeMemSettings", 1, 1, 0);

/* writes a copy of the settings */
class SafeMemSettingsSaveJob : public job::JobItem {
public:
	SafeMemSettingsSaveJob(const SettingMap &values)
		: job::JobItem("SafeMemSettingsSaveJob", NULL), m_values(values),
		  m_powerLock("SafeMemSaveJob")
	{
	}

	virtual ~SafeMemSettingsSaveJob()
	{
	}

	virtual int Run()
	{
		s_saveSemaphore.Acquire();
		int result = Write();

		s_saveSemaphore.Release();
		return result;
	}

	virtual void Finish(int result)
	{
	}

	int32_t Write();

	SettingMap m_values;
	PowerLock m_powerLock;
};

/* the terminated string's size */
static inline uint32_t GetStringSize(const string &text)
{
	return text.length() + 1;
}

static inline uint32_t GetWStringSize(const wstring &text)
{
	return text.length() * sizeof(wchar_t) + sizeof(wchar_t);
}

inline __attribute__((noinline)) int32_t SafeMemSettingsSaveJob::Write()
{
	PowerLockScope scope(m_powerLock);
	uint32_t size;
	SafeMemHeader header;

	sce_paf_memset(&size, 0, sizeof(size));
	sce_paf_memset(&header, 0, sizeof(header));

	/* no settings while they are written */
	int32_t result = sceAppMgrSaveSafeMemory(&size, sizeof(size), 0);

	if (result != (int32_t)sizeof(size))
		return result;

	uint32_t offset = sizeof(size);

	for (SettingMap::iterator it = m_values.begin(); it != m_values.end(); ++it) {
		string name(it->first);

		if (name.length() == 0)
			continue;

		const SettingValue &value = it->second;

		header.type = value.m_type;
		header.nameSize = GetStringSize(name);
		if (header.type == SettingValue::TYPE_INT)
			header.valueSize = sizeof(int32_t);
		else if (header.type == SettingValue::TYPE_INT64)
			header.valueSize = sizeof(int64_t);
		else if (header.type == SettingValue::TYPE_STRING)
			header.valueSize = GetStringSize(string(value.ToString()));
		else if (header.type == SettingValue::TYPE_WSTRING)
			header.valueSize = GetWStringSize(wstring(value.ToWString()));
		else
			continue;

		result = sceAppMgrSaveSafeMemory(&header, sizeof(header), offset);
		if (result != (int32_t)sizeof(header))
			return result;
		offset += sizeof(header);

		uint32_t nameSize = header.nameSize;

		result = sceAppMgrSaveSafeMemory(name.c_str(), nameSize, offset);
		if (nameSize != (uint32_t)result)
			return result;
		offset += header.nameSize;

		uint32_t valueSize = header.valueSize;

		if (header.type == SettingValue::TYPE_INT) {
			int32_t number = value.ToInt();

			result = sceAppMgrSaveSafeMemory(&number, valueSize, offset);
		} else if (header.type == SettingValue::TYPE_INT64) {
			int64_t number = value.ToInt64();

			result = sceAppMgrSaveSafeMemory(&number, valueSize, offset);
		} else if (header.type == SettingValue::TYPE_STRING) {
			string text = string(value.ToString());

			result = sceAppMgrSaveSafeMemory(text.c_str(), valueSize, offset);
		} else if (header.type == SettingValue::TYPE_WSTRING) {
			wstring text = wstring(value.ToWString());

			result = sceAppMgrSaveSafeMemory(text.c_str(), valueSize, offset);
		}
		if (valueSize != (uint32_t)result)
			return result;
		offset += header.valueSize;
	}

	size = offset - sizeof(size);
	result = sceAppMgrSaveSafeMemory(&size, sizeof(size), 0);
	if (result != (int32_t)sizeof(size))
		return result;
	return 0;
}

SafeMemSettings::SafeMemSettings()
{
}

SafeMemSettings::~SafeMemSettings()
{
}

int32_t SafeMemSettings::Load()
{
	uint32_t size;
	int32_t result = sceAppMgrLoadSafeMemory(&size, sizeof(size), 0);

	if (result != (int32_t)sizeof(size))
		return result;
	result = 0;
	if (size != 0) {
		if (size > SAFE_MEM_SIZE)
			return -1;

		char *data = new char[size];

		if (data != NULL) {
			uint32_t wanted = size;
			uint32_t loaded = sceAppMgrLoadSafeMemory(data, wanted, sizeof(size));

			if (wanted == loaded) {
				uint32_t offset = 0;

				while (offset < size) {
					SafeMemHeader header;
					uint32_t nameOffset = offset + sizeof(header);

					if (nameOffset > size) {
						result = -1;
						break;
					}
					sce_paf_memcpy(&header, &data[offset], sizeof(header));

					uint32_t valueOffset = nameOffset + header.nameSize;

					if (valueOffset + header.valueSize > size ||
					    header.nameSize == 0 || header.valueSize == 0) {
						result = -1;
						break;
					}

					const char *name = &data[nameOffset];

					if (name[header.nameSize - 1] != '\0') {
						result = -1;
						break;
					}
					if (header.type == SettingValue::TYPE_INT) {
						if (header.valueSize != sizeof(int32_t)) {
							result = -1;
							break;
						}

						int32_t value = 0;

						sce_paf_memcpy(&value, &data[valueOffset],
							       sizeof(value));
						SetInt(name, value);
					} else if (header.type == SettingValue::TYPE_STRING) {
						const char *value = &data[valueOffset];

						if (value[header.valueSize - 1] != '\0') {
							result = -1;
							break;
						}
						SetString(name, value);
					} else {
						result = -1;
						break;
					}
					offset = valueOffset + header.valueSize;
				}
			} else {
				result = loaded;
			}
		} else {
			result = -1;
		}
		if (data != NULL)
			delete[] data;
	}
	return result;
}

int32_t SafeMemSettings::Save()
{
	SafeMemSettingsSaveJob job(m_values);

	return job.Write();
}

int32_t SafeMemSettings::SaveAsync(job::JobQueue *queue)
{
	if (queue == NULL)
		queue = job::JobQueue::default_queue;

	common::SharedPtr<job::JobItem> item(new SafeMemSettingsSaveJob(m_values));

	return queue->Enqueue(item);
}

int32_t SafeMemSettings::GetInt(const char *name, int32_t defaultValue)
{
	SettingMap::iterator it = m_values.find(string(name));

	if (it == m_values.end())
		return defaultValue;
	return it->second.ToInt();
}

int32_t SafeMemSettings::SetInt(const char *name, int32_t value)
{
	m_values[string(name)].Set(value);
	return 0;
}

string SafeMemSettings::GetString(const char *name, const char *defaultValue)
{
	SettingMap::iterator it = m_values.find(string(name));

	if (it == m_values.end())
		return string(defaultValue != NULL ? defaultValue : "");

	const string &value = it->second.ToString();

	return string(value);
}

int32_t SafeMemSettings::SetString(const char *name, const char *value)
{
	m_values[string(name)] = value != NULL ? string(value) : string("");
	return 0;
}
